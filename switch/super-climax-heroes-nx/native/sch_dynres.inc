// The dynamic resolution's rules, by themselves so that tools/tests/dynres can
// run them on a PC.
//
// Fed the GPU's own time for each frame (WiinxPortMenuFrameCost, libdol-nx patch
// 0028). It was told once a second how long the render thread had waited for the
// GPU: a special move was over, or 60 frames had taken 1.4 s, before the size
// changed, and it then stayed small for up to 80 s with 40% of the GPU unused
// (testing run 2). Now it answers within about eight frames, takes the step
// that is predicted to fit, and goes back as soon as the larger size would fit.
struct DynamicResolution {
    struct Step {
        int percent;   // of the chosen size, each way
        bool relief;   // anisotropic filtering and FXAA rest
        float cost;    // the GPU's time against the full size's
    };
    // (75%: only for what does not fit otherwise, a screen of effects; it was
    // blurry when it stayed, and it does not stay. 60%: Wizard's special move, the
    // camera inside its fire: 17.5 ms a frame at 75%, testing run 3. 50%: Zolda's
    // explosion, 470 layers of it a frame: 16.5 ms at 60%, testing run 5)
    static constexpr Step kSteps[] = {
        {100, false, 1.00f}, {90, false, 0.84f}, {85, false, 0.77f}, {85, true, 0.70f}, {75, true, 0.60f}, {60, true, 0.42f}, {50, true, 0.31f}};
    static constexpr int kLast = static_cast<int>(sizeof(kSteps) / sizeof(kSteps[0])) - 1;
    static constexpr uint32_t kFrameUs = 16667;
    static constexpr uint32_t kOverUs = 15600;   // three frames running above this: smaller
    static constexpr uint32_t kWellOverUs = 19000;  // two frames above this already are enough
    static constexpr uint32_t kFitsUs = 14000;   // what the smaller size is to come to
    static constexpr uint32_t kRoomUs = 12800;   // a larger size is taken when it comes to less
    static constexpr uint32_t kSettle = 4;       // frames after a change whose times are the old size's
    static constexpr uint32_t kCalm = 30;        // frames looked at before going up
    static constexpr uint32_t kHoldMs = 500, kHoldMostMs = 8000;

    int step = 0;

    // one frame's GPU time (0: not measured); true when `step` has changed
    bool frame(uint32_t gpuUs, uint64_t nowMs) {
        if (gpuUs == 0) {
            return false;
        }
        if (settle_ != 0) {
            --settle_;
            return false;
        }
        over_ = gpuUs > kOverUs ? over_ + 1 : 0;
        overSum_ = over_ == 0 ? 0 : overSum_ + gpuUs;
        ++count_;
        sum_ += gpuUs;
        most_ = gpuUs > most_ ? gpuUs : most_;
        if ((over_ >= 3 || (over_ == 2 && overSum_ > 2 * kWellOverUs)) && step < kLast) {
            const float each = static_cast<float>(overSum_ / over_);
            int to = step + 1;
            while (to < kLast && each * kSteps[to].cost / kSteps[step].cost > static_cast<float>(kFitsUs)) {
                ++to;
            }
            // (the scene is still growing: the size just taken, down or back up, did not
            // last a second or two. One step further at once, not two more late frames
            // on: testing run 6 went 85, 60, 50% while eleven frames were late)
            if (to < kLast && ((droppedAt_ != 0 && nowMs - droppedAt_ < 1500) || (raisedAt_ != 0 && nowMs - raisedAt_ < 1500))) {
                ++to;
            }
            // (a size that did not last is waited for longer the next time)
            if (raisedAt_ != 0 && nowMs - raisedAt_ < 3000) {
                holdMs_ = holdMs_ * 2 < kHoldMostMs ? holdMs_ * 2 : kHoldMostMs;
            }
            droppedAt_ = nowMs;
            change(to);
            return true;
        }
        if (count_ < kCalm) {
            return false;
        }
        const float each = static_cast<float>(sum_ / count_), most = static_cast<float>(most_);
        count_ = 0;
        sum_ = 0;
        most_ = 0;
        if (nowMs - droppedAt_ > 30000) {
            holdMs_ = kHoldMs;
        }
        if (step == 0 || nowMs - droppedAt_ < holdMs_) {
            return false;
        }
        int to = step;
        for (int i = step - 1; i >= 0; --i) {
            const float grows = kSteps[i].cost / kSteps[step].cost;
            if (each * grows < static_cast<float>(kRoomUs) && most * grows < static_cast<float>(kOverUs)) {
                to = i;
            }
        }
        if (to == step) {
            return false;
        }
        raisedAt_ = nowMs;
        change(to);
        return true;
    }

    // the setting switched off
    bool reset() {
        const bool changed = step != 0;
        *this = DynamicResolution{};
        return changed;
    }

private:
    void change(int to) {
        step = to;
        settle_ = kSettle;
        over_ = count_ = 0;
        overSum_ = sum_ = 0;
        most_ = 0;
    }
    uint32_t settle_ = 0, over_ = 0, count_ = 0, most_ = 0;
    uint64_t overSum_ = 0, sum_ = 0;
    uint64_t raisedAt_ = 0, droppedAt_ = 0;
    uint32_t holdMs_ = kHoldMs;
};
