// STEMS (V1.26, backlog 79): the firmware side of StemSplit.h (what each source and each effect return adds to the
// master bus) and StemRecorder.h (the take, the rings, the card, the files).
//
// Three places take part:
//   - the audio interrupt (processAudioRouting, processAudioSend): decides block by block whether the block is recorded
//     (stem_blockStart), splits it and appends one block per stream to the stream's ring in the SDRAM;
//   - the 1 ms tick (stem_pump, from SysTick in stm32h7xx_it.c): writes the rings to the card in chunks by DMA, straight to
//     the files' sectors, one chunk at a time, never waiting;
//   - the main loop (stem_service): makes the files at the start (full length, one unbroken run of clusters each, so a
//     chunk's sector is known without FatFs), rewrites the marker every few seconds, and cuts the files to their length
//     and writes their headers at the end.
#include "Controller.h"
#include "StemCopy.h"

extern Controller controller;  // main.cpp

extern "C" {
int SD_RawWriteStart(const uint8_t* buff, uint32_t sector, uint32_t count);  // sd_diskio.c
int SD_RawWritePoll(void);
extern volatile UINT SdBad;
extern volatile uint8_t SdLongCall;
}

namespace {

// Each source's own copies of the linear modules on its way (the EQ's six bands, both filters), run with the coefficients of
// the block: the real modules' states are the sum of these (exactly while DRIVE is 0).
struct StemCopy {
    EqState eq[2][6];                  // [channel][band]: low shelf, high shelf, peaks 1-4
    GlideChannel ch[2][2], old[2][2];  // [filter][channel]: the running structure and the one fading out
};
StemCopy stemCopy[kSplitMaxSources];
SplitSnapshot stemSnap;
SplitModule stemMods[kRouteModuleCount];
float stemWork[2u * kSplitWorkNodes * I2S_BLOCK_SIZE];
GlideTable stemTable[2];  // FILTER 1 and 2: this block's coefficients, made once and read by every source's copy
static_assert(I2S_BLOCK_SIZE <= kStemCopyBlock, "the copies' kernels take the audio block");
float stemFxInL[I2S_BLOCK_SIZE], stemFxInR[I2S_BLOCK_SIZE];        // an effect's input (it runs in place)
float stemResL[3][I2S_BLOCK_SIZE], stemResR[3][I2S_BLOCK_SIZE];    // FX1, FX2, REVERB: output minus the dry share of the input
const float kStemZero[I2S_BLOCK_SIZE] = {0.0f};

const uint32_t kStemBlockBytes = I2S_BLOCK_SIZE * kStemFrameBytes;  // 256
const uint32_t kStemMarkerEveryMs = 4000;
const char kStemDirName[] = "Stems";
const char kStemMarkerPath[] = "Stems/REC.TXT";
const float kStemRest = 1.0e-15f;  // a copy's state this small is at rest (-300 dB): a silent input leaves its output at 0
uint32_t stemCpuLimit = 0;  // the safety stop (StemRecorder.h, stemCpuFull): cycles, set when a take is armed
uint16_t stemCpuOver = 0;   // blocks in a row over it

// The stream of source i_ of the router (0 the line-in, 1 the metronome, 2.. the layers).
inline uint8_t stemStreamOfSource(uint8_t i_) { return (i_ == 0) ? STEM_LINE : ((i_ == 1) ? STEM_CLICK : static_cast<uint8_t>(i_ - 2)); }

// The return of effect module m_ (0 FX1, 1 FX2, 2 REVERB), or -1.
inline int8_t stemReturnOf(uint8_t m_) { return (m_ == NODE_FX1) ? 0 : ((m_ == NODE_FX2) ? 1 : ((m_ == NODE_REV) ? 2 : -1)); }
const uint8_t kStemReturnStream[3] = {STEM_FX1, STEM_FX2, STEM_REV};

inline bool stemAtRest(const float* v_, uint16_t n_) {
    for (uint16_t i = 0; i < n_; i++) {
        if (!(fabsf(v_[i]) < kStemRest)) return false;
    }
    return true;
}

inline void stemFeed() {
    IWDG1->KR = 0xAAAA;
    reinterpret_cast<WdStage*>(WATCHDOG_STAGE_ADDRESS)->loops++;  // a step of the files is progress, not a stall
}

// The files' work of one pass (making, cutting, removing a file of up to an hour): on FAT32 one FatFs call walks the FAT for
// seconds, so each sector the card moves meanwhile feeds the watchdog (sd_diskio.c, SdLongCall).
struct StemLongCall {
    StemLongCall() { SdLongCall = 1; }
    ~StemLongCall() { SdLongCall = 0; }
};

}  // namespace

// Called by the SD driver after each sector while a StemLongCall is open.
extern "C" void SD_LongCallStep(void) { stemFeed(); }

// The 1 ms tick (stm32h7xx_it.c, SysTick, the lowest interrupt).
extern "C" void stemPump(void) { controller.stem_pump(); }

////////////////////////////////////////////////////////////////////////////////
/* The audio interrupt -------------------------------------------------------*/
////////////////////////////////////////////////////////////////////////////////

bool Controller::stem_blockStart(const RouteSource* sources_, uint8_t count_) {
    /// @brief Before routeBlock: whether this block is recorded (StemRecorder.h, stemTakeBlock) and, if the take splits the mix,
    /// the routing state the block starts from and what each module does to one source's signal. True: split this block.
    stemRecBlock = false;
    stemSplitOn = false;
    const uint8_t st = stemTake.state;
    if ((st != STEM_ARMED) && (st != STEM_REC) && (st != STEM_TAIL)) return false;
    if (stemCardFailed) {
        stemTake.result = STEM_END_CARD;
        stemTake.state = STEM_FLUSH;
        return false;
    }
    // the safety stop: the blocks before this one kept using nearly all of their time (the take ends, saved up to here)
    if (stemCpuFull(stemCpuOver, dspLoad.last, stemCpuLimit)) {
        stemTake.result = STEM_END_CPU;
        stemTake.state = STEM_FLUSH;
        return false;
    }
    const bool bar = stemBarFlag;
    stemBarFlag = false;
    const bool playing = playActive && !metronome.precountState;
    // room for this block of the stems and, a block late, the MIX of the last one (the limiter's look-ahead)
    const bool room = stemRoomFor(stemPlan, stemJobsDone, stemProduced, 2u * kStemBlockBytes);
    stemRecBlock = stemTakeBlock(stemTake, bar, playing, room, stemMixPeak, I2S_BLOCK_SIZE);
    if (stemRecBlock) stemBlockIndex = stemTake.frames / I2S_BLOCK_SIZE - 1u;
    if (stemRecBlock && (stemBlockIndex == 0)) {
        for (uint8_t s = 0; s < kStemStreams; s++) stemPeakTop[s] = 0.0f;  // the take's loudest, from its first block
    }

    // The copies run while the take is armed too, so they have the history of the real modules when it starts.
    if ((stemMask & ~(1u << STEM_MIX)) == 0) return false;
    if (!stemRecBlock && (stemTake.state != STEM_ARMED)) return false;
    splitSnapshot(stemSnap, routeState, sources_, count_);
    const bool dub = dubMix.on;
    stemMods[NODE_EQ] = {(eq.active || eq.genTransition.active) ? SPLIT_OWN : SPLIT_PASS, 1.0f, 1.0f};
    for (uint8_t f = 0; f < 2; f++) stemMods[NODE_F1 + f] = {(filter[f].active || filter[f].genTransition.active) ? SPLIT_OWN : SPLIT_PASS, 1.0f, 1.0f};
    // An effect: its dry share (DRY of the page, 0 in DUB mode); off, it passes the signal (CHAIN) or gives nothing (DUB).
    for (uint8_t e = 0; e < 2; e++) {
        if (effect[e].active || effect[e].genTransition.active) {
            const float g = effectDryGain(e);
            stemMods[NODE_FX1 + e] = {SPLIT_GAIN, g, g};
        } else {
            stemMods[NODE_FX1 + e] = dub ? SplitModule{SPLIT_GAIN, 0.0f, 0.0f} : SplitModule{SPLIT_PASS, 1.0f, 1.0f};
        }
    }
    if (reverb.active || reverb.genTransition.active) {
        const float g = (reverb.genTransition.active ? ((reverb.dryFloat * reverb.genTransition.activeWet) + reverb.genTransition.activeDry) : reverb.dryFloat) * fxDryScale;
        stemMods[NODE_REV] = {SPLIT_GAIN, g, g};
    } else {
        stemMods[NODE_REV] = dub ? SplitModule{SPLIT_GAIN, 0.0f, 0.0f} : SplitModule{SPLIT_PASS, 1.0f, 1.0f};
    }
    stemSplitOn = true;
    return true;
}

void Controller::stem_moduleIn(uint8_t module_) {
    /// @brief Inside routeBlock, before an effect runs in place: keeps its input for the return (a recorded block only).
    const int8_t r = stemReturnOf(module_);
    if (!stemSplitOn || (r < 0) || !((stemMask >> kStemReturnStream[r]) & 1u)) return;
    const float* l = (r == 0) ? audioEffect[0] : ((r == 1) ? audioEffect[1] : audioReverb_L);
    const float* rr = (r == 0) ? stereoDsp.nodeR[3] : ((r == 1) ? stereoDsp.nodeR[4] : audioReverb_R);
    memcpy(stemFxInL, l, sizeof(stemFxInL));
    memcpy(stemFxInR, rr, sizeof(stemFxInR));
}

void Controller::stem_moduleOut(uint8_t module_) {
    /// @brief Inside routeBlock, after an effect ran: its return, what it gave beyond the dry share of its input.
    const int8_t r = stemReturnOf(module_);
    if (!stemSplitOn || (r < 0) || !((stemMask >> kStemReturnStream[r]) & 1u)) return;
    const float* l = (r == 0) ? audioEffect[0] : ((r == 1) ? audioEffect[1] : audioReverb_L);
    const float* rr = (r == 0) ? stereoDsp.nodeR[3] : ((r == 1) ? stereoDsp.nodeR[4] : audioReverb_R);
    splitResidual<I2S_BLOCK_SIZE>(stemMods[module_], stemFxInL, stemFxInR, l, rr, stemResL[r], stemResR[r]);
}

void Controller::stem_blockSplit(const RoutePatch& patch_, const RouteSource* sources_) {
    /// @brief After routeBlock: each recorded source through its own copies and the effects' dry shares to the master bus, and each
    /// recorded return from its effect on; appended to the rings when the block is recorded.

    // The filters' copies do what this block's glideBlock() did to the filter's own states (a start, a new TYPE or SLOPE),
    // and read the block's coefficients from one table made here.
    for (uint8_t f = 0; f < 2; f++) {
        if (!(filter[f].active || filter[f].genTransition.active)) continue;
        for (uint8_t i = 0; i < kSplitMaxSources; i++) {
            if ((stemMask >> stemStreamOfSource(i)) & 1u) glideFollow(filter[f].glide, stemCopy[i].ch[f], stemCopy[i].old[f]);
        }
        glideTableMake(filter[f].glide, stemTable[f], I2S_BLOCK_SIZE);
    }
    // A stream that reached nothing of the master bus this block is silent.
    auto take = [this](uint8_t s_, const SplitOut& o_) {
        const float* l = o_.l ? o_.l : kStemZero;
        const float* r = o_.r ? o_.r : kStemZero;
        if (o_.l) stem_meter(s_, l, r);
        if (stemRecBlock) stem_append(s_, l, r);
    };
    for (uint8_t i = 0; i < kSplitMaxSources; i++) {
        const uint8_t s = stemStreamOfSource(i);
        if (!((stemMask >> s) & 1u)) continue;
        take(s, splitSource<I2S_BLOCK_SIZE>(patch_, stemSnap, stemMods, sources_[i], i, stemWork,
                                            [this, i](uint8_t m_, float* l_, float* r_, bool silent_) { return stem_runCopy(i, m_, l_, r_, silent_); }));
    }
    for (uint8_t r = 0; r < 3; r++) {
        const uint8_t s = kStemReturnStream[r];
        if (!((stemMask >> s) & 1u)) continue;
        const uint8_t module = static_cast<uint8_t>(NODE_FX1 + r);
        take(s, splitReturn<I2S_BLOCK_SIZE>(patch_, stemSnap, stemMods, module, stemResL[r], stemResR[r], stemWork));
    }
}

void Controller::stem_meter(uint8_t stream_, const float* l_, const float* r_) {
    /// @brief The page's meter of a stream: its loudest sample this block, kept until the screen looks and for the take.
    float p = 0.0f;
    for (uint16_t i = 0; i < I2S_BLOCK_SIZE; i++) p = fmaxf(p, fmaxf(fabsf(l_[i]), fabsf(r_[i])));
    p = finiteOrZero(p);
    if (p > stemPeakNow[stream_]) stemPeakNow[stream_] = p;
    if (p > stemPeakTop[stream_]) stemPeakTop[stream_] = p;
}

bool Controller::stem_runCopy(uint8_t source_, uint8_t module_, float* l_, float* r_, bool silent_) {
    /// @brief Source source_'s copy of linear module module_ on the pair l_ / r_, in place: the module's filters with the module's
    /// coefficients of this block and the copy's own states (processAudioEq, processAudioFilter; the kernels: StemCopy.h).
    /// False: skipped (a silent input and a copy at rest give silence; l_ / r_ stay all zero).
    StemCopy& c = stemCopy[source_];
    if (module_ == NODE_EQ) {
        if (silent_ && stemAtRest(&c.eq[0][0].x1, 48)) return false;
        const EqFilter* band[6] = {&eq.filterLowShelf, &eq.filterHighShelf, &eq.filterPeak[0], &eq.filterPeak[1], &eq.filterPeak[2], &eq.filterPeak[3]};
        const bool on[6] = {eq.gainLowShelf != kEqGainZero, eq.gainHighShelf != kEqGainZero, eq.gainPeak[0] != kEqGainZero,
                            eq.gainPeak[1] != kEqGainZero, eq.gainPeak[2] != kEqGainZero, eq.gainPeak[3] != kEqGainZero};
        const bool fading = eq.genTransition.active;
        float inL[I2S_BLOCK_SIZE], inR[I2S_BLOCK_SIZE];  // the dry input while the EQ fades in or out
        if (fading) {
            memcpy(inL, l_, sizeof(inL));
            memcpy(inR, r_, sizeof(inR));
        }
        // band by band over the block: the same filters in the same order as the module's sample by sample
        for (uint8_t k = 0; k < 6; k++) {
            if (!on[k]) continue;
            const EqFilter& b = *band[k];
            stemEqBandPair(b.b0, b.b1, b.b2, b.a1, b.a2, &c.eq[0][k].x1, &c.eq[1][k].x1, l_, r_, I2S_BLOCK_SIZE);
        }
        if (fading) {
            const float aW = eq.genTransition.activeWet, aD = eq.genTransition.activeDry;
            for (uint16_t i = 0; i < I2S_BLOCK_SIZE; i++) {
                l_[i] = (l_[i] * aW) + (inL[i] * aD);
                r_[i] = (r_[i] * aW) + (inR[i] * aD);
            }
        }
        historySanitize(&c.eq[0][0].x1, 48);
        return true;
    }
    if ((module_ != NODE_F1) && (module_ != NODE_F2)) return true;
    const uint8_t f = static_cast<uint8_t>(module_ - NODE_F1);
    if (silent_ && stemAtRest(&c.ch[f][0].s1.ic1, 10) && stemAtRest(&c.old[f][0].s1.ic1, 10)) return false;
    Filter& flt = filter[f];
    float wetL[I2S_BLOCK_SIZE], wetR[I2S_BLOCK_SIZE];
    glideCopyPair(stemTable[f], c.ch[f], c.old[f], l_, r_, wetL, wetR, I2S_BLOCK_SIZE);
    const bool fading = flt.genTransition.active;
    const float wet = fading ? flt.genTransition.activeWet : flt.wetFloat;
    const float dry = fading ? flt.genTransition.activeDry : flt.dryFloat;
    for (uint16_t i = 0; i < I2S_BLOCK_SIZE; i++) {
        l_[i] = (wetL[i] * wet) + (l_[i] * dry);
        r_[i] = (wetR[i] * wet) + (r_[i] * dry);
    }
    historySanitize(&c.ch[f][0].s1.ic1, 10);
    historySanitize(&c.old[f][0].s1.ic1, 10);
    return true;
}

void Controller::stem_append(uint8_t stream_, const float* l_, const float* r_) {
    /// @brief One block of stream stream_ into its ring, as WAV frames (left, right, 32-bit float).
    const uint32_t at = (stemBlockIndex * kStemBlockBytes) % stemPlan.ringBytes;
    float* dst = reinterpret_cast<float*>(stemRing + stemSlot[stream_] * stemPlan.ringBytes + at);
    for (uint16_t i = 0; i < I2S_BLOCK_SIZE; i++) {
        dst[2 * i] = finiteOrZero(l_[i]);
        dst[2 * i + 1] = finiteOrZero(r_[i]);
    }
}

void Controller::stem_hissBlock(bool hissOn_) {
    /// @brief The hiss bed's block (Generator.h) as it goes into the master, when the take records it.
    if (!stemSplitOn || !((stemMask >> STEM_HISS) & 1u)) return;
    const float* l = hissOn_ ? genDsp.hissL : kStemZero;
    const float* r = hissOn_ ? genDsp.hissR : kStemZero;
    stem_meter(STEM_HISS, l, r);
    if (stemRecBlock) stem_append(STEM_HISS, l, r);
}

void Controller::stem_mixBlock(const float* l_, const float* r_) {
    /// @brief What the output plays now (after volume, OUT TONE and the limiter; null: silence while muted). The limiter plays the
    /// block before this one, so this is the MIX of the last block: once it is in, every stream has that block.
    const uint8_t st = stemTake.state;
    if ((st == STEM_ARMED) || (st == STEM_REC) || (st == STEM_TAIL) || stemMixDue) {
        // the MIX's place in its ring (none when CUSTOM leaves the MIX out: the block still counts for the other streams)
        const bool keep = stemMixDue && (stemSlot[STEM_MIX] < stemCountN);
        float* dst = keep ? reinterpret_cast<float*>(stemRing + stemSlot[STEM_MIX] * stemPlan.ringBytes + (stemMixIndex * kStemBlockBytes) % stemPlan.ringBytes) : nullptr;
        float peak = 0.0f;
        for (uint16_t i = 0; i < I2S_BLOCK_SIZE; i++) {
            const float a = l_ ? finiteOrZero(l_[i]) : 0.0f, b = r_ ? finiteOrZero(r_[i]) : 0.0f;
            if (dst) {
                dst[2 * i] = a;
                dst[2 * i + 1] = b;
            }
            peak = fmaxf(peak, fmaxf(fabsf(a), fabsf(b)));
        }
        stemMixPeak = peak;
        if ((stemMask >> STEM_MIX) & 1u) {
            if (peak > stemPeakNow[STEM_MIX]) stemPeakNow[STEM_MIX] = peak;
            if (peak > stemPeakTop[STEM_MIX]) stemPeakTop[STEM_MIX] = peak;
        }
        if (stemMixDue) stemProduced = stemProduced + kStemBlockBytes;
    }
    stemMixDue = stemRecBlock;
    stemMixIndex = stemBlockIndex;
}

////////////////////////////////////////////////////////////////////////////////
/* The card writer (1 ms tick) -----------------------------------------------*/
////////////////////////////////////////////////////////////////////////////////

void Controller::stem_pump() {
    /// @brief The next chunk to the card, round-robin over the streams (stemNextJob), by DMA straight to the file's sectors. Never
    /// waits: a chunk in flight is looked at again next tick; none starts while the main loop has the card (sd_diskio.c).
    const uint8_t st = stemTake.state;
    if ((st < STEM_ARMED) || (st > STEM_FLUSH) || !stemRing) return;
    if (stemJobBusy) {
        const int r = SD_RawWritePoll();
        if (r == 0) return;
        stemJobBusy = false;
        if (r < 0) {
            stemCardFailed = true;
            return;
        }
        stemJobsDone = stemJobsDone + 1u;
    }
    if (stemCardFailed) return;
    StemJob job;
    if (!stemNextJob(stemPlan, stemJobsDone, stemProduced, st == STEM_FLUSH, job)) return;
    const uint8_t* src = stemRing + job.stream * stemPlan.ringBytes + job.ringOffset;
    const uint32_t sector = stemSector[job.stream] + job.dataOffset / kStemSector;
    const int r = SD_RawWriteStart(src, sector, job.bytes / kStemSector);
    if (r == 0) {
        stemJobBusy = true;
    } else if (r < 0) {
        stemCardFailed = true;
    }
}

////////////////////////////////////////////////////////////////////////////////
/* The main loop -------------------------------------------------------------*/
////////////////////////////////////////////////////////////////////////////////

// Nothing below runs in the audio path: the card's files, the page and the screen are compiled for size (the flash is nearly full).
#pragma GCC push_options
#pragma GCC optimize("Os")

bool Controller::stem_running() const {
    const uint8_t st = stemTake.state;
    return (st != STEM_OFF) && (st != STEM_DONE);
}

uint32_t Controller::stem_sourcesMask() const {
    /// @brief The streams WHAT would record now (PLAYED: what sounds or may sound).
    StemSources s{};
    for (uint8_t i = 0; i < kLayerLibrarySize; i++) {
        if ((layerLibrary[i].sampleLoaded >= 0) || (layerLibrary[i].instLoaded >= 0) || layer_canPlay(i)) s.layerLoaded = static_cast<uint16_t>(s.layerLoaded | (1u << i));  // a generator too
    }
    s.lineIn = (mixer.liVolume > 0) && !mixer.liMute && (dubMix.on ? !dubMix.lineMute : (routeMaskFromEntry(mixer.liMixerInMode) != 0));
    s.click = metronome.active;
    s.fx1 = effect[0].active;
    s.fx2 = effect[1].active;
    s.rev = reverb.active;
    s.hiss = (genMix.hissType != HISS_OFF);
    return stemStreamsFor(stemWhat, s, stemCustom);
}

void Controller::stem_ask(uint8_t alert_) {
    /// @brief The STEMS field asks first (ADD confirms, CLEAR cancels); its screen is shown under the question.
    if (alertFlag || sdTestRun.running || (menu != IO_MENU)) return;
    if ((ioPage == 0) && (menuTab != kIoStemsTab)) {
        preMenuTab = menuTab;
        menuTab = kIoStemsTab;
        lcd_transitionSelect();
        lcd_drawLaneView();
    }
    alertFlag = true;
    alertType = static_cast<AlertType>(alert_);
    lcd_drawAlert();
}

void Controller::stem_pageStep(EncoderFunc f_, bool up_) {
    /// @brief One step of a field of the STEMS page (an encoder or the up and down keys). While a take is being made, runs or
    /// is saved, only REC (to stop it) and STREAM move.
    const uint8_t st = stemTake.state;
    const bool live = (st == STEM_ARMED) || (st == STEM_REC) || (st == STEM_TAIL);
    if (f_ == ENC_STEMS_REC) {
        if (live) {
            stem_ask(ALERT_STEMSSTOP);
        } else if (up_ && !stem_running()) {
            stem_ask(ALERT_STEMSREC);
        }
        return;
    }
    if (f_ == ENC_STEMS_STREAM) {
        stemCursor = static_cast<uint8_t>((stemCursor + kStemStreams + (up_ ? 1 : -1)) % kStemStreams);
    } else {
        if (stem_running()) return;  // the take's streams and length are set
        if (f_ == ENC_STEMS_WHAT) {
            const uint8_t was = stemWhat;
            stemWhat = static_cast<uint8_t>((stemWhat + kStemWhatCount + (up_ ? 1 : -1)) % kStemWhatCount);
            if ((stemWhat == STEM_WHAT_CUSTOM) && (stemCustom == 0)) {
                // CUSTOM starts from what was chosen before (PLAYED, ALL or the MIX)
                stemWhat = was;
                stemCustom = stem_sourcesMask();
                stemWhat = STEM_WHAT_CUSTOM;
            }
        } else if (f_ == ENC_STEMS_LENGTH) {
            if (up_ && (stemLength + 1 < kStemLengthCount)) stemLength++;
            if (!up_ && (stemLength > 0)) stemLength--;
        } else if (f_ == ENC_STEMS_IN) {
            if (stemWhat != STEM_WHAT_CUSTOM) {
                stemCustom = stem_sourcesMask();  // IN turned on PLAYED, ALL or MIX ONLY: CUSTOM, from that set
                stemWhat = STEM_WHAT_CUSTOM;
            }
            stemCustom = up_ ? (stemCustom | (1u << stemCursor)) : (stemCustom & ~(1u << stemCursor));
        } else {
            return;
        }
        stemNote = nullptr;
    }
    lcd_drawStemSettings();
}

bool Controller::stem_padToggle(uint8_t layer_) {
    /// @brief A pad on the STEMS page with CUSTOM and no take: its layer goes in or out (the pad does not play). False: the pad
    /// does what it always does.
    if ((menu != IO_MENU) || (ioPage != 1) || (stemWhat != STEM_WHAT_CUSTOM) || stem_running() || alertFlag || (layer_ >= kStemLayers)) return false;
    stemCustom ^= 1u << layer_;
    stemCursor = layer_;
    stemNote = nullptr;
    lcd_drawStemSettings();
    return true;
}

void Controller::io_togglePage() {
    /// @brief The I/O key tapped again on the I/O page (or its STEMS field turned): the STEMS page, and back.
    if (alertFlag) return;
    ioPage = ioPage ? 0 : 1;
    preMenuTab = menuTab;
    menuTab = 0;
    lcd_drawIoMenu();
    lcd_transitionSelect();
    encoder_update();
    if (ioPage == 1) viewFull = true;  // the STEMS page's screen, drawn new (from the lanes or the STEMS field's)
}

void Controller::lcd_drawIoPage2() {
    /// @brief The STEMS page: REC, WHAT, LENGTH, STREAM and IN; the lanes show its screen.
    lcd_drawMenuIcon(IO_MENU);
    lcd_setMenuHeaderState(CYAN);
    lcd.clearRect(kMenuNumX, kMenuNumY, 7, 9);
    lcd.drawText("2", 1, kMenuNumX, kMenuNumY);  // the page, where a layer menu shows its layer
    // the headers here, not from kEncoderFuncDataLibrary: a const table of a header is copied into each file that reads it (4.8 KB)
    static const char* const kHeader[8] = {"REC       ", "WHAT      ", "LENGTH    ", "STREAM    ", "IN        ", "          ", "          ", "          "};
    for (uint8_t f = 0; f < 8; f++) {
        lcd_setMenuHeaderState(CYAN);
        lcd.drawText(kHeader[f], kMenuHeaderTextSize, kMenuHeaderX[f], kMenuHeaderY[f]);
        lcd_setMenuSignState(CYAN);
        lcd.drawText((f == 2) ? "MIN" : "   ", kMenuSignTextSize, kMenuSignBoxX[f], kMenuSignBoxY[f]);
        lcd_setMenuTextState(BLACK);
        lcd.drawText("        ", kMenuTextBoxTextSize, kMenuTextBoxX[f], kMenuTextBoxY[f]);
        lcd_setMenuDataState(WHITE);
        lcd.drawText("          ", kMenuDataTextSize, kMenuDataX[f], kMenuDataY[f]);
        lcd_drawStemPageData(f);
    }
}

void Controller::lcd_drawStemPageData(uint8_t field_) {
    /// @brief One value of the STEMS page (0 REC, 1 WHAT, 2 LENGTH, 3 STREAM with its sound under it, 4 IN).
    if ((menu != IO_MENU) || (ioPage != 1) || (field_ > kIoPage2LastTab)) return;
    stem_fillView();
    char text[16];
    const char* shown = text;
    switch (field_) {
        case 0:
            shown = stemRecText(stemView, text);
            break;
        case 1:
            snprintf(text, sizeof text, "%10s", kStemWhatName[stemWhat % kStemWhatCount]);
            shown = text;
            break;
        case 2:
            snprintf(text, sizeof text, "%10u", static_cast<unsigned>(kStemLengthMinutes[stemLength % kStemLengthCount]));
            break;
        case 3:
            snprintf(text, sizeof text, "%10s", stemLabel(stemCursor, dubMix.on));
            break;
        default:
            snprintf(text, sizeof text, "%10s", ((stemView.mask >> stemCursor) & 1u) ? "YES" : "NO");
            break;
    }
    lcd_setMenuDataState(((field_ == 0) && stem_running()) ? RED : WHITE);
    lcd.drawText(shown, kMenuDataTextSize, kMenuDataX[field_], kMenuDataY[field_]);
    if (field_ == 3) {
        // the layer's sound under its number
        char box[kMenuTextBoxTextSize + 1];
        snprintf(box, sizeof box, "%8.8s", (stemCursor < kStemLayers) ? stemView.names[stemCursor] : "");
        lcd_setMenuTextState(YELLOW);
        lcd.drawText(box, kMenuTextBoxTextSize, kMenuTextBoxX[3], kMenuTextBoxY[3]);
    }
}

bool Controller::stem_monitorRow() {
    /// @brief During a take, the monitor's second row (MEM on every page) shows the take: REC and its time, ARMED, SAVING, with
    /// the buffer as its bar. False: no take, the row is MEM (drawn again when a take has just ended).
    const uint8_t st = stemTake.state;
    if (!stem_running()) {
        if (stemMonitorKey != 0) {
            stemMonitorKey = 0;
            lcd.setBackColor(BLACK);
            lcd.clearRect(kMonitorX, kMonitorMemTextY, kMonitorBarWidth, 9);
            lcd.setFont(FONT_05x07);
            lcd.setAlignment(LEFT);
            lcd.setForeColor(GRAY_75);
            lcd.drawText("MEM", 3, kMonitorX, kMonitorMemTextY);
            monitorMemDrawn = 0xFFFFFFFFu;
        }
        return false;
    }
    const uint32_t fill = stemRingFill(stemPlan, stemJobsDone, stemProduced);
    const uint32_t seconds = stemTake.frames / kStemRate;
    const uint32_t key = 2u + ((static_cast<uint32_t>(st) << 24) | ((fill / 4u) << 16) | (seconds & 0xFFFFu));
    if (key == stemMonitorKey) return true;
    stemMonitorKey = key;
    char t[12];
    if ((st == STEM_REC) || (st == STEM_TAIL)) {
        const unsigned m = static_cast<unsigned>(seconds / 60u), sec = static_cast<unsigned>(seconds % 60u);
        snprintf(t, sizeof t, "REC %02u:%02u", (m > 99u) ? 99u : m, sec);  // a take is at most an hour (LENGTH)
    } else {
        snprintf(t, sizeof t, "%-9s", (st == STEM_ARMED) ? "ARMED" : ((st == STEM_PREPARE) ? "PREPARING" : "SAVING"));
    }
    lcd.setBackColor(BLACK);
    lcd.setFont(FONT_05x07);
    lcd.setAlignment(LEFT);
    lcd.setForeColor(((st == STEM_REC) || (st == STEM_TAIL)) ? RED : YELLOW);
    lcd.drawText(t, 9, kMonitorX, kMonitorMemTextY);
    const uint16_t w = static_cast<uint16_t>((fill > 100u ? 100u : fill) * kMonitorBarWidth / 100u);
    if (w > 0) {
        lcd.setForeColor((fill >= 80u) ? RED : ((fill >= 50u) ? YELLOW : GREEN));
        lcd.fillRect(kMonitorX, kMonitorMemBarY, w, kMonitorBarHeight);
    }
    if (w < kMonitorBarWidth) {
        lcd.setForeColor(GRAY_35);
        lcd.fillRect(kMonitorX + w, kMonitorMemBarY, kMonitorBarWidth - w, kMonitorBarHeight);
    }
    return true;
}

void Controller::stem_start() {
    /// @brief ADD on RECORD STEMS?: the main loop makes the files (stem_prepareStep), then the take waits for a bar.
    lcd_clearAlert();
    if (stem_running()) return;
    stemNote = nullptr;
    stemStep = 0;
    stemTake.state = STEM_PREPARE;
    stemDrawnState = 0xFF;
}

void Controller::stem_stop() {
    /// @brief ADD on STOP THE STEMS?: the take ends at the next bar (armed: it is cancelled; in its tail: now).
    lcd_clearAlert();
    stemTake.stopAsked = true;
    stemDrawnState = 0xFF;
}

bool Controller::stem_planMemory() {
    /// @brief The rings: as large as the free part of the sample pool allows (up to 3 s per stream, StemRecorder.h), in one gap at its
    /// top, so the samples loaded during the take keep the low part.
    PoolBlock used[kSamplePoolMaxBlocks];
    uint8_t n = 0;
    for (uint8_t i = 0; i < kSampleSectorLibrarySize; i++) {
        if (sampleSectorLibrary[i].active) used[n++] = {sampleSectorLibrary[i].address - RAM_SAMPLE_ADDRESS, sampleSectorLibrary[i].bytes};
    }
    uint32_t avail = samplePool_freeBytes(0xFF);
    for (uint8_t tries = 0; tries < 24; tries++) {
        StemPlan p;
        if (!stemPlanMake(avail, stemCountN, p)) return false;
        const int64_t at = samplePoolFindTop(used, n, kSamplePoolBytes, stemCountN * p.ringBytes);
        if (at >= 0) {
            stemPlan = p;
            stemRingOffset = static_cast<uint32_t>(at);
            stemRingTotal = stemCountN * p.ringBytes;
            stemRing = reinterpret_cast<uint8_t*>(RAM_SAMPLE_ADDRESS + stemRingOffset);
            return true;
        }
        avail = (avail / 4u) * 3u;  // the free space is in pieces: a smaller plan
    }
    return false;
}

bool Controller::stem_makeFile(uint8_t slot_) {
    /// @brief One file of the take at its full length, one unbroken run of clusters (f_expand), with its header; notes where its data
    /// starts on the card. A card without a run that long gives a shorter take (every file is then cut to the shortest).
    char path[64];
    snprintf(path, sizeof path, "%s/%s/%s", kStemDirName, stemFiles.dir, stemFiles.name[slot_]);
    FIL& f = sd.file;
    if (f_open(&f, path, FA_CREATE_ALWAYS | FA_WRITE) != FR_OK) return false;
    uint32_t frames = stemTake.maxFrames;
    FRESULT r = FR_DENIED;
    for (;;) {
        stemFeed();
        r = f_expand(&f, stemFileBytes(frames), 1);
        stemFeed();
        if (r != FR_DENIED) break;
        frames = (frames / 2u) & ~31u;
        if (frames < static_cast<uint32_t>(kStemMinMinutes) * 60u * kStemRate) break;
    }
    FATFS* fs = f.obj.fs;
    bool ok = (r == FR_OK) && fs && (fs->ssize == kStemSector) && (f.obj.sclust >= 2);
    if (ok) {
        stemTake.maxFrames = frames;  // the later files need no more than this one got
        stemSector[slot_] = fs->database + (f.obj.sclust - 2u) * fs->csize + kStemDataOffset / kStemSector;
        uint8_t head[512], data[8];
        stemWavHeader(head, 0);
        stemWavDataHeader(data, 0);
        UINT bw = 0;
        ok = (f_lseek(&f, 0) == FR_OK) && (f_write(&f, head, sizeof head, &bw) == FR_OK) && (bw == sizeof head);
        ok = ok && (f_lseek(&f, kStemDataOffset - 8u) == FR_OK) && (f_write(&f, data, sizeof data, &bw) == FR_OK) && (bw == sizeof data);
    }
    ok = (f_close(&f) == FR_OK) && ok;
    if (!ok) f_unlink(path);
    return ok;
}

bool Controller::stem_writeHeader(const char* path_, uint32_t frames_, bool cut_) {
    /// @brief A file of a take finished: cut to frames_ (cut_) and its header written for that length.
    FIL& f = sd.file;
    if (f_open(&f, path_, FA_OPEN_EXISTING | FA_WRITE) != FR_OK) return false;
    bool ok = true;
    if (cut_) {
        stemFeed();
        ok = (f_lseek(&f, stemFileBytes(frames_)) == FR_OK) && (f_truncate(&f) == FR_OK);
        stemFeed();
    }
    uint8_t head[512], data[8];
    stemWavHeader(head, frames_);
    stemWavDataHeader(data, frames_);
    UINT bw = 0;
    ok = ok && (f_lseek(&f, 0) == FR_OK) && (f_write(&f, head, sizeof head, &bw) == FR_OK) && (bw == sizeof head);
    ok = ok && (f_lseek(&f, kStemDataOffset - 8u) == FR_OK) && (f_write(&f, data, sizeof data, &bw) == FR_OK) && (bw == sizeof data);
    ok = (f_close(&f) == FR_OK) && ok;
    return ok;
}

void Controller::stem_writeMarker() {
    /// @brief Stems/REC.TXT: the take's folder, its files and the frames every file safely has on the card (one sector, written
    /// over itself). Left behind by a power loss, it lets the next start finish the files (stem_recover).
    stemMarkerMs = HAL_GetTick();
    stemFiles.frames = stemOnCard(stemPlan, stemJobsDone, stemProduced) / kStemFrameBytes;
    char text[kStemMarkerBytes];
    if (!stemMarkerWrite(stemFiles, text)) return;
    FIL& f = sd.file;
    if (f_open(&f, kStemMarkerPath, FA_OPEN_ALWAYS | FA_WRITE) != FR_OK) return;
    UINT bw = 0;
    f_write(&f, text, kStemMarkerBytes, &bw);
    f_close(&f);
}

void Controller::stem_removeTake() {
    /// @brief A take that recorded nothing (cancelled, or its files could not be made): its files, its folder and the marker go.
    char path[64];
    for (uint8_t i = 0; i < stemFiles.count; i++) {
        snprintf(path, sizeof path, "%s/%s/%s", kStemDirName, stemFiles.dir, stemFiles.name[i]);
        f_unlink(path);
        stemFeed();
    }
    snprintf(path, sizeof path, "%s/%s", kStemDirName, stemFiles.dir);
    f_unlink(path);
    f_unlink(kStemMarkerPath);
}

void Controller::stem_prepareStep() {
    /// @brief Making the take, one step per pass of the main loop (each file takes up to a second or two: the screen and the keys
    /// stay alive between them). Step 0 plans it, steps 1 to n make the files, then the marker and the take is armed.
    const StemLongCall longCall;
    auto fail = [this](const char* note_) {
        if (stemStep > 0) stem_removeTake();
        stemRing = nullptr;
        stemRingTotal = 0;
        stemMask = 0;
        stemNote = note_;
        stemTake.state = STEM_OFF;
        stemDrawnState = 0xFF;
    };
    if (!sd.ready) {
        fail("NO SD CARD");
        return;
    }
    if (stemStep == 0) {
        // 1. WHAT, the files' names and the memory
        stemMask = stem_sourcesMask();
        stemCountN = 0;
        stemFiles = StemMarker();
        for (uint8_t s = 0; s < kStemStreams; s++) {
            stemSlot[s] = 0xFF;
            if (!((stemMask >> s) & 1u)) continue;
            const char* name = "";
            if (s < kStemLayers) {
                const Layer& layer = layerLibrary[s];
                name = (layer.sampleLoaded >= 0) ? layer.sampleLoadedData.nameLong : ((layer.instLoaded >= 0) ? layer.instLoadedData.nameLong : "");
            }
            stemSlot[s] = stemCountN;
            stemFileName(s, name, dubMix.on, stemFiles.name[stemCountN]);
            stemCountN++;
        }
        stemFiles.count = stemCountN;
        if (stemCountN == 0) {
            fail("NOTHING TO RECORD - CHOOSE THE STREAMS OF CUSTOM");
            return;
        }
        if (!stem_planMemory()) {
            fail("NOT ENOUGH SAMPLE MEMORY FREE FOR THE BUFFERS");
            return;
        }
        // 2. THE FOLDER: Stems/T001_120BPM, the number after the highest there
        stemFeed();
        f_mkdir(kStemDirName);
        uint16_t number = 0;
        if (f_opendir(&sd.dir, kStemDirName) == FR_OK) {
            for (;;) {
                if ((f_readdir(&sd.dir, &sd.fileInfo) != FR_OK) || (sd.fileInfo.fname[0] == 0)) break;
                const uint16_t t = stemTakeNumber(sd.fileInfo.fname);
                if (t > number) number = t;
            }
            f_closedir(&sd.dir);
        }
        if (number >= 999) {
            fail("999 TAKES IN STEMS/ - MOVE THEM OFF THE CARD");
            return;
        }
        stemTakeDir(static_cast<uint16_t>(number + 1), rhythm.tempo, stemFiles.dir);
        char path[40];
        snprintf(path, sizeof path, "%s/%s", kStemDirName, stemFiles.dir);
        if (f_mkdir(path) != FR_OK) {
            fail("THE CARD DID NOT TAKE THE FOLDER");
            return;
        }
        // 3. HOW LONG: an hour, or what the free space holds (64 MB stay free for songs and autosave)
        stemFeed();
        DWORD freeClusters = 0;
        FATFS* fs = nullptr;
        uint32_t frames = 0;
        if ((f_getfree(SDPath, &freeClusters, &fs) == FR_OK) && fs) {
            const uint32_t cluster = static_cast<uint32_t>(fs->csize) * kStemSector;
            uint64_t freeBytes = static_cast<uint64_t>(freeClusters) * cluster;
            const uint64_t keep = 64ull * 1024ull * 1024ull;
            freeBytes = (freeBytes > keep) ? (freeBytes - keep) : 0;
            frames = stemFramesForSpace(freeBytes, stemCountN, cluster);
        }
        stemFeed();
        const uint32_t longest = static_cast<uint32_t>(kStemLengthMinutes[stemLength % kStemLengthCount]) * 60u * kStemRate;  // LENGTH
        if (frames > longest) frames = longest;
        if (frames < static_cast<uint32_t>(kStemMinMinutes) * 60u * kStemRate) {
            stemStep = 1;  // the folder goes too
            stemFiles.count = 0;
            fail("NOT ENOUGH FREE SPACE ON THE CARD");
            return;
        }
        stemTake.maxFrames = frames;
        stemStep = 1;
        return;
    }
    if (stemStep <= stemCountN) {
        // 4. ONE FILE PER PASS
        if (!stem_makeFile(static_cast<uint8_t>(stemStep - 1))) {
            stemFiles.count = static_cast<uint8_t>(stemStep - 1);  // the ones made before go
            fail("THE CARD COULD NOT MAKE THE FILES");
            return;
        }
        stemStep++;
        stemDrawnState = 0xFF;  // the screen shows the progress
        return;
    }
    // 5. ARMED: the counters from zero, the copies at rest, the marker on the card
    stemProduced = 0;
    stemJobsDone = 0;
    stemJobBusy = false;
    stemCardFailed = false;
    stemRecBlock = false;
    stemMixDue = false;
    stemMixPeak = 0.0f;
    stemBlockIndex = stemMixIndex = 0;
    for (uint8_t i = 0; i < kSplitMaxSources; i++) stemCopy[i] = StemCopy();
    stemCpuLimit = stemCpuLimitOf(loadBlockBudget(SystemCoreClock, I2S_BLOCK_SIZE, static_cast<uint32_t>(AUDIO_SAMPLE_RATE)));
    stemCpuOver = 0;
    for (uint8_t s = 0; s < kStemStreams; s++) {
        stemPeakNow[s] = stemPeakTop[s] = 0.0f;
        stemMeterDb[s] = -99.0f;
    }
    stemTake.frames = 0;
    stemTake.stopAsked = false;
    stemTake.result = STEM_END_STOP;
    stem_writeMarker();
    stemBarFlag = false;
    __DSB();
    stemTake.state = STEM_ARMED;
    stemDrawnState = 0xFF;
}

void Controller::stem_finishStep() {
    /// @brief The take ended and its data is on the card: each file cut to the length recorded and its header written, one per pass;
    /// then the marker goes. A take with nothing recorded leaves nothing behind.
    const StemLongCall longCall;
    const uint32_t frames = (stemCardFailed ? stemOnCard(stemPlan, stemJobsDone, stemProduced) : stemProduced) / kStemFrameBytes;
    if (!sd.ready) {
        // the card went: the marker (if it is still there) finishes the files at the next start with a card
        stemStep = stemCountN;
    } else if (stemStep < stemCountN) {
        char path[64];
        snprintf(path, sizeof path, "%s/%s/%s", kStemDirName, stemFiles.dir, stemFiles.name[stemStep]);
        if (frames == 0) {
            f_unlink(path);
        } else if (!stem_writeHeader(path, frames, true)) {
            stemCardFailed = true;
        }
        stemStep++;
        stemDrawnState = 0xFF;
        return;
    }
    if (sd.ready) {
        if (frames == 0) {
            char path[40];
            snprintf(path, sizeof path, "%s/%s", kStemDirName, stemFiles.dir);
            f_unlink(path);
        }
        f_unlink(kStemMarkerPath);
    }
    if (stemCardFailed && (stemTake.result != STEM_END_CANCEL)) stemTake.result = STEM_END_CARD;
    if ((frames == 0) && (stemTake.result == STEM_END_STOP)) stemTake.result = STEM_END_CANCEL;
    stemView.hasLast = true;
    stemView.lastFrames = frames;
    stemView.lastFiles = (frames > 0) ? stemCountN : 0;
    stemRing = nullptr;  // the memory is the samples' again
    stemRingTotal = 0;
    stemTake.state = STEM_DONE;
    stemDrawnState = 0xFF;
}

void Controller::stem_service() {
    /// @brief Each pass of the main loop: the steps of making or finishing the files, the marker while recording, the card's
    /// state, and the STEMS field and screen.
    const uint8_t st = stemTake.state;
    if (st == STEM_PREPARE) {
        watchdog_stage(WD_STAGE_STEMS);
        stem_prepareStep();
    } else if (st == STEM_FLUSH) {
        if (stemCardFailed || (stemFlushed(stemPlan, stemJobsDone, stemProduced) && !stemJobBusy)) {
            stemStep = 0;
            stemTake.state = STEM_FINISH;
            stemDrawnState = 0xFF;
        }
    } else if (st == STEM_FINISH) {
        watchdog_stage(WD_STAGE_STEMS);
        stem_finishStep();
    } else if ((st == STEM_ARMED) || (st == STEM_REC) || (st == STEM_TAIL)) {
        if (!sd.ready || SdBad) stemCardFailed = true;  // the audio ends the take at its next block
        if ((st != STEM_ARMED) && sd.ready && !SdBad && ((HAL_GetTick() - stemMarkerMs) >= kStemMarkerEveryMs)) {
            watchdog_stage(WD_STAGE_STEMS);
            stem_writeMarker();
        }
    }
    lcd_refreshStemView();
}

void Controller::stem_recover() {
    /// @brief At start-up: a marker left behind means a take was cut off (a power loss, a restart). Its files are cut to what was
    /// safely on the card and get their headers; the marker goes.
    if (!sd.ready) return;
    const StemLongCall longCall;
    FIL& f = sd.file;
    if (f_open(&f, kStemMarkerPath, FA_READ) != FR_OK) return;
    char text[kStemMarkerBytes];
    UINT br = 0;
    const bool read = (f_read(&f, text, sizeof text, &br) == FR_OK);
    f_close(&f);
    StemMarker m;
    if (read && stemMarkerRead(text, static_cast<uint16_t>(br), m)) {
        char path[64];
        for (uint8_t i = 0; i < m.count; i++) {
            snprintf(path, sizeof path, "%s/%s/%s", kStemDirName, m.dir, m.name[i]);
            if (m.frames == 0) {
                f_unlink(path);
            } else {
                stem_writeHeader(path, m.frames, true);
            }
            stemFeed();
        }
        if (m.frames == 0) {
            snprintf(path, sizeof path, "%s/%s", kStemDirName, m.dir);
            f_unlink(path);
        }
        stemFiles = m;
        stemCountN = m.count;
        stemView.hasLast = (m.frames > 0);
        stemView.lastFrames = m.frames;
        stemView.lastFiles = m.count;
        stemTake.result = STEM_END_RESTART;
        stemNote = "THE LAST TAKE WAS CUT OFF - ITS FILES WERE FINISHED AT START-UP";
    }
    f_unlink(kStemMarkerPath);
}

void Controller::stem_fillView() {
    /// @brief What the STEMS field and screen show (StemRecorder.h, StemView).
    StemView& v = stemView;
    const bool running = stem_running();
    v.state = stemTake.state;
    v.result = stemTake.result;
    v.what = stemWhat;
    v.dub = dubMix.on;
    v.mask = running ? stemMask : stem_sourcesMask();
    v.frames = stemTake.frames;
    v.fill = running ? stemRingFill(stemPlan, stemJobsDone, stemProduced) : 0;
    v.maxMinutes = (running && (stemTake.state != STEM_PREPARE)) ? (stemTake.maxFrames / (60u * kStemRate)) : 0;
    v.cardRate100 = 0;
    for (uint8_t c = 0; c < kSdTestClocks; c++) {
        // what the card wrote in the SD TEST at the clock in use (if a test ran since start-up)
        if ((kSdTestDivider[c] == hsd2.Init.ClockDiv) && (sdTestRun.clock[c].state == SDT_PASSED)) v.cardRate100 = sdTestRate100(sdTestRun.clock[c].write);
    }
    strncpy(v.dir, stemFiles.dir, sizeof(v.dir) - 1);
    v.dir[sizeof(v.dir) - 1] = 0;
    v.note = stemNote;
    if ((stemTake.state == STEM_PREPARE) && (stemStep > 0)) {
        static char progress[48];
        snprintf(progress, sizeof progress, "MAKING FILE %u OF %u", static_cast<unsigned>((stemStep <= stemCountN) ? stemStep : stemCountN), static_cast<unsigned>(stemCountN));
        v.note = progress;
    }
    v.length = stemLength;
    v.page = (ioPage == 1);
    v.cursor = stemCursor;
    for (uint8_t i = 0; i < kStemLayers; i++) {
        char name[16];
        layerShortName(i, name, sizeof name);
        snprintf(v.names[i], sizeof v.names[i], "%.8s", name);
        for (int8_t k = static_cast<int8_t>(strlen(v.names[i])) - 1; (k >= 0) && (v.names[i][k] == ' '); k--) v.names[i][k] = 0;
    }
    for (uint8_t s = 0; s < kStemStreams; s++) {
        v.meterDb[s] = running ? stemMeterDb[s] : -99.0f;  // the bars live while a take runs; the numbers stay: the last take's loudest
        v.topDb[s] = stemDb(stemPeakTop[s]);
    }
}

void Controller::lcd_drawStemSettings() {
    /// @brief A setting of the STEMS page changed: its fields and the screen's plan and streams drawn over themselves.
    for (uint8_t f = 1; f <= kIoPage2LastTab; f++) lcd_drawStemPageData(f);
    if ((menu != IO_MENU) || alertFlag || ((ioPage == 0) && (menuTab != kIoStemsTab))) return;
    stem_fillView();
    GsLcd g{lcd};
    stemDrawTitle(g, stemView);
    stemDrawPlan(g, stemView);
    stemDrawGrid(g, stemView);
}

void Controller::lcd_drawIo_StemsData() {
    /// @brief The STEMS field (8th of the I/O page, StemRecorder.h): WHAT, or the take's state and time; on the STEMS page, REC.
    if (menu != IO_MENU) return;
    if (ioPage == 1) {
        lcd_drawStemPageData(0);
        return;
    }
    stem_fillView();
    char buf[12];
    lcd_setMenuDataState(WHITE);
    lcd.drawText(stemFieldText(stemView, buf), kMenuDataTextSize, kMenuDataX[kIoStemsTab], kMenuDataY[kIoStemsTab]);
}

void Controller::lcd_drawStemViewData() {
    /// @brief The STEMS screen in the lanes while its field is selected (StemScreens.h).
    stem_fillView();
    GsLcd g{lcd};
    stemDraw(g, stemView);
    stemDrawnState = stemTake.state;
    stemDrawMs = HAL_GetTick();
}

void Controller::lcd_refreshStemView() {
    /// @brief From the main loop: the field when the take's state changes, and the screen, four times a second while a take runs
    /// (the time and the buffer drawn over themselves, the rest when the state changes).
    if (menu != IO_MENU) return;
    const uint8_t st = stemTake.state;
    const uint32_t now = HAL_GetTick();
    const bool changed = (st != stemDrawnState);
    if (!changed && (!stem_running() || ((now - stemDrawMs) < kMonitorPeriodMs))) return;
    stemDrawMs = now;
    if (alertFlag) return;  // the question stays on top; drawn when it closes
    for (uint8_t s = 0; s < kStemStreams; s++) {
        // the meters: the loudest since the last look, then falling
        const float p = stemPeakNow[s];
        stemPeakNow[s] = 0.0f;
        stemMeterDb[s] = stemMeterFall(stemMeterDb[s], p);
    }
    lcd_drawIo_StemsData();
    if ((ioPage == 0) && (menuTab != kIoStemsTab)) {
        stemDrawnState = st;
        return;
    }
    stem_fillView();
    GsLcd g{lcd};
    if (changed) {
        stemDraw(g, stemView);
        if (ioPage == 1) {
            for (uint8_t f = 1; f <= kIoPage2LastTab; f++) lcd_drawStemPageData(f);
        }
    } else {
        stemDrawTake(g, stemView);
        stemDrawMeters(g, stemView);
    }
    stemDrawnState = st;
}

#pragma GCC pop_options
