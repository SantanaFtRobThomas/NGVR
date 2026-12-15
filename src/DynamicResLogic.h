#pragma once
#include <algorithm>
#include <utility>

namespace ngvr::dynres
{
    struct Tuning
    {
        float floor = 0.5f;
        float step = 0.05f;
        float lateShare = 0.05f;
        float downShare = 0.9f;
        float upShare = 0.85f;
        int   window = 45;
        int   holdFrames = 450;
        float ultra = 0;
        float modelBelow = 0;
    };

    enum class Step { kNone, kDown, kUp, kKept, kUndone, kProbe, kProbeBack };

    struct Controller
    {
        static constexpr int kJudge = 2;   // one window's mean moves about 1% at a steady scene (batch-1207), as much as a step changes it

        Tuning t;
        float ratio = 1.0f;

        int n = 0, late = 0, gpuN = 0;
        double frameSum = 0, gpuSum = 0;
        bool hitch = false;
        int baseN = 0, baseFrames = 0, baseLate = 0;
        double baseSum = 0, baseGpu = 0;
        bool descending = false;
        float start = 1.0f, best = 1.0f;
        double startMean = 0, lastMean = 0, lastGpu = 0, bestMean = 0;
        bool probing = false;
        float probeFrom = 1.0f;
        double probeMean = 0;
        bool downNext = true;
        bool crossed = false;
        float crossFrom = 0;
        double crossGpu = -1, modelCost = -1, ultraGpu = -1;
        bool costNext = false;
        int hold = 0;
        double holdMean = 0;
        int ended = 0;
        // the last judgement, for the log
        double windowMean = 0, windowGpu = -1;
        int windowLate = 0, windowFrames = 0;

        float Lo() const { return std::clamp(t.floor, 0.05f, 1.0f); }
        // 1.52: DLSS's least input rounds up a pixel (1169 of 2337); over that, a third is a cliff
        bool HasUltra() const { return t.ultra > 0 && t.ultra < Lo() - 1e-4f && Lo() <= t.ultra * 1.52f; }
        bool AtUltra() const { return HasUltra() && ratio < Lo() - 1e-4f; }
        bool CanDown() const { return ratio > Lo() + 1e-4f || (HasUltra() && ratio > t.ultra + 1e-4f); }
        float NextDown() const { return ratio > Lo() + 1e-4f ? std::max(Lo(), ratio - t.step) : t.ultra; }
        float NextUp() const { return AtUltra() ? Lo() : std::min(1.0f, ratio + t.step); }
        int Rung(float a_ratio) const
        {
            if (HasUltra() && a_ratio < Lo() - 1e-4f) return 2;
            return t.modelBelow > 0 && a_ratio < t.modelBelow - 1e-4f ? 1 : 0;
        }
        int Rung() const { return Rung(ratio); }

        void SetRatio(float a_ratio)
        {
            ratio = a_ratio;
            baseN = baseFrames = baseLate = 0;
            baseSum = baseGpu = 0;
        }

        // once a frame after the tuning's set: the ultra rung's third is a share of the ask, so it moves
        void Fit()
        {
            if (AtUltra() && ratio < (t.ultra + Lo()) * 0.5f) {
                if (ratio < t.ultra - 1e-4f || ratio > t.ultra + 1e-4f) SetRatio(t.ultra);
                return;
            }
            if (const float r = std::clamp(ratio, std::min(Lo(), 1.0f), 1.0f); r != ratio) SetRatio(r);
        }
        // where the ladder crossed is in ratios of the old ask, so it's forgotten
        void NewAsk(bool a_atUltra)
        {
            crossFrom = 0;
            crossGpu = modelCost = ultraGpu = -1;
            costNext = crossed = descending = probing = false;
            if (a_atUltra) SetRatio(HasUltra() ? t.ultra : Lo());
            else SetRatio(std::clamp(ratio, std::min(Lo(), 1.0f), 1.0f));
        }

        Step Add(float a_frameMs, float a_gpuMs, float a_periodMs)
        {
            if (hold > 0) --hold;
            ++n;
            frameSum += a_frameMs;
            if (a_frameMs > a_periodMs * 4.0f) hitch = true;
            if (a_frameMs > a_periodMs * 1.05f) ++late;
            if (a_gpuMs >= 0) { gpuSum += a_gpuMs; ++gpuN; }
            if (n < std::max(1, t.window)) return Step::kNone;
            const bool dropped = std::exchange(hitch, false) || gpuN == 0;
            if (!dropped) {
                ++baseN;
                baseFrames += n;
                baseLate += late;
                baseSum += frameSum;
                baseGpu += gpuSum / gpuN;
            }
            n = 0; late = 0; gpuN = 0; frameSum = 0; gpuSum = 0;
            if (dropped || baseN < kJudge) return Step::kNone;

            const double mean = baseSum / baseFrames;
            const double gpu = baseGpu / baseN;
            windowMean = mean; windowGpu = gpu; windowLate = baseLate; windowFrames = baseFrames;
            const bool isLate = baseLate > t.lateShare * baseFrames;
            const bool gpuHeavy = gpu > t.downShare * a_periodMs;
            auto holdNow = [&](double a_mean) { hold = t.holdFrames << std::min(ended, 3); holdMean = a_mean; ++ended; };
            if (hold > 0 && mean > holdMean * 1.05) { hold = 0; ended = 0; downNext = true; }

            if (probing) {
                if (isLate && mean > probeMean * 1.005) {
                    probing = false;
                    downNext = true;
                    holdNow(probeMean);
                    SetRatio(probeFrom);
                    return Step::kProbeBack;
                }
                ended = 0;
                if (!isLate || ratio >= 1.0f - 1e-4f) { probing = false; ResetBase(); return Step::kNone; }
                probeFrom = ratio;
                probeMean = mean;
                SetRatio(NextUp());
                return Step::kProbe;
            }
            if (descending && std::exchange(crossed, false)) {   // a lower rung restarts the descent, judged on its own frames, so it goes on down, not back up
                if (std::exchange(costNext, false) && Rung() == 1) {
                    const double r = ratio / crossFrom;
                    modelCost = std::max(0.0, gpu - crossGpu * r * r);
                }
                if (Rung() == 2) ultraGpu = gpu;
                start = best = ratio;
                startMean = lastMean = bestMean = mean;
                lastGpu = gpu;
                if (!isLate) {
                    descending = false;
                    ended = 0;
                    if (Rung() == 1 && AboveLate(std::min(1.0f, ratio + t.step), a_periodMs)) { hold = t.holdFrames; holdMean = mean; }
                    ResetBase();
                    return Step::kNone;
                }
                if (CanDown()) {
                    StepDown(gpu);
                    return Step::kDown;
                }
                descending = false;
                downNext = false;
                holdNow(mean);
                ResetBase();
                return Step::kNone;
            }
            if (descending) {
                if (mean < bestMean * 0.99) { bestMean = mean; best = ratio; }
                if (!isLate) { descending = false; ended = 0; ResetBase(); return Step::kNone; }
                const bool shorter = mean < lastMean * 0.995;
                const bool gpuShorter = gpuHeavy && gpu < lastGpu * 0.99;
                if ((shorter || gpuShorter) && CanDown()) {
                    lastMean = mean;
                    lastGpu = gpu;
                    StepDown(gpu);
                    return Step::kDown;
                }
                descending = false;
                downNext = false;
                if (bestMean < startMean * 0.98) {
                    if (best != ratio) SetRatio(best); else ResetBase();
                    hold = t.holdFrames;   // a step kept: the hold doesn't grow
                    holdMean = bestMean;
                    ended = 0;
                    return Step::kKept;
                }
                holdNow(startMean);
                SetRatio(start);
                return Step::kUndone;
            }
            if (isLate && hold == 0) {
                // the ultra rung is left only when the span fits, else a third slightly late tries the floor every hold
                const bool canDown = gpuHeavy && CanDown(),
                           canUp = ratio < 1.0f - 1e-4f && (!AtUltra() || gpu * (Lo() / ratio) < t.upShare * a_periodMs);
                if (canDown && (downNext || !canUp)) {
                    descending = true;
                    start = best = ratio;
                    startMean = lastMean = bestMean = mean;
                    lastGpu = gpu;
                    StepDown(gpu);
                    return Step::kDown;
                }
                if (canUp) {
                    probing = true;
                    probeFrom = ratio;
                    probeMean = mean;
                    SetRatio(NextUp());
                    return Step::kProbe;
                }
            }
            if (!isLate && AtUltra() && hold == 0) {
                // the dearer model's least ratio can cost more than the cheaper one's: a load between them stuck at a third
                const bool top = modelCost >= 0 && crossGpu >= 0 && ultraGpu > 0 && crossFrom > Lo() + 1e-4f &&
                                 crossGpu * (gpu / ultraGpu) < t.upShare * a_periodMs;
                if (top || gpu * (Lo() / ratio) < t.upShare * a_periodMs) {   // the side's ratio, not its square: the model and much else don't go with the pixels
                    probing = true;
                    probeFrom = ratio;
                    probeMean = mean;
                    SetRatio(top ? crossFrom : Lo());
                    return Step::kProbe;
                }
            }
            if (!isLate && ratio < 1.0f - 1e-4f && !AtUltra()) {
                const float next = std::min(1.0f, ratio + t.step);
                const double grown = gpu * (next / ratio) * (next / ratio);   // as if all of it went with the pixels: errs high
                if (Rung(next) < Rung() && AboveLate(next, a_periodMs)) {   // plain steps up crossed back every judgement, restarting DLSS's history every 1.5 to 3 s
                    if (hold == 0) {
                        probing = true;
                        probeFrom = ratio;
                        probeMean = mean;
                        SetRatio(next);
                        return Step::kProbe;
                    }
                } else if (grown < t.upShare * a_periodMs) { SetRatio(next); ended = 0; return Step::kUp; }
                // plain steps up grow the dearer model's extra with the pixels too, leaving it at its least ratio
                if (Rung() == 1 && hold == 0 && modelCost >= 0 && crossFrom > ratio + 1e-4f &&
                    (gpu - modelCost) * (crossFrom / ratio) < t.upShare * a_periodMs) {
                    probing = true;
                    probeFrom = ratio;
                    probeMean = mean;
                    SetRatio(crossFrom);
                    return Step::kProbe;
                }
            }
            ResetBase();
            return Step::kNone;
        }

    private:
        bool AboveLate(float a_ratio, float a_periodMs) const
        {
            if (crossGpu < 0 || crossFrom <= 0) return false;
            const double r = a_ratio / crossFrom;
            return crossGpu * r * r >= t.upShare * a_periodMs;
        }
        void StepDown(double a_gpu)
        {
            const int was = Rung();
            const float from = ratio;
            SetRatio(NextDown());
            crossed = Rung() > was;
            if (was == 0 && Rung() == 1) { crossFrom = from; crossGpu = a_gpu; costNext = true; }
        }
        // fresh windows for the next judgement, so a scene that changes is seen within two
        void ResetBase() { SetRatio(ratio); }
    };
}
