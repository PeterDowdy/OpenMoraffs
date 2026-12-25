#include "openmoraffs/audio/pc_speaker.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace openmoraffs {

namespace {

constexpr float kMaxSquareAmplitude = 16000.0f;

} // namespace

void PcSpeaker::enqueue_locked(float freq_hz, int duration_ms) {
    if (duration_ms <= 0) {
        return;
    }
    if (queue_.size() >= kMaxQueuedSegments) {
        queue_.pop_front();
    }
    queue_.push_back(ToneSegment{freq_hz, duration_ms});
}

void PcSpeaker::play_tone(float freq_hz, int duration_ms) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!enabled_) {
        return;
    }
    enqueue_locked(freq_hz, duration_ms);
}

void PcSpeaker::play_sfx(SfxId sfx) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!enabled_) {
        return;
    }

    switch (sfx) {
        case SfxId::Step:
            enqueue_locked(110.0f, 18);
            break;
        case SfxId::Bump:
            enqueue_locked(95.0f, 35);
            enqueue_locked(70.0f, 45);
            break;
        case SfxId::Door:
            enqueue_locked(220.0f, 35);
            enqueue_locked(330.0f, 45);
            enqueue_locked(440.0f, 30);
            break;
        case SfxId::Ladder:
            enqueue_locked(260.0f, 30);
            enqueue_locked(0.0f, 15);
            enqueue_locked(330.0f, 30);
            enqueue_locked(0.0f, 15);
            enqueue_locked(415.0f, 40);
            break;
        case SfxId::Attack:
            enqueue_locked(680.0f, 22);
            enqueue_locked(480.0f, 22);
            enqueue_locked(320.0f, 26);
            break;
        case SfxId::Hit:
            enqueue_locked(180.0f, 25);
            enqueue_locked(520.0f, 20);
            enqueue_locked(140.0f, 40);
            break;
        case SfxId::Miss:
            enqueue_locked(520.0f, 25);
            enqueue_locked(380.0f, 35);
            break;
        case SfxId::MonsterHit:
            enqueue_locked(150.0f, 35);
            enqueue_locked(110.0f, 35);
            enqueue_locked(80.0f, 55);
            break;
        case SfxId::SpellCast:
            enqueue_locked(523.25f, 30);
            enqueue_locked(659.25f, 30);
            enqueue_locked(783.99f, 30);
            enqueue_locked(1046.50f, 45);
            enqueue_locked(880.00f, 35);
            break;
        case SfxId::Heal:
            enqueue_locked(392.00f, 45);
            enqueue_locked(493.88f, 45);
            enqueue_locked(587.33f, 55);
            enqueue_locked(783.99f, 80);
            break;
        case SfxId::LevelUp:
            enqueue_locked(523.25f, 70);
            enqueue_locked(659.25f, 70);
            enqueue_locked(783.99f, 70);
            enqueue_locked(1046.50f, 120);
            enqueue_locked(0.0f, 25);
            enqueue_locked(783.99f, 60);
            enqueue_locked(1046.50f, 180);
            break;
        case SfxId::ShopBuy:
            enqueue_locked(987.77f, 40);
            enqueue_locked(1318.51f, 80);
            break;
        case SfxId::Death:
            enqueue_locked(440.00f, 110);
            enqueue_locked(392.00f, 110);
            enqueue_locked(349.23f, 110);
            enqueue_locked(293.66f, 130);
            enqueue_locked(220.00f, 220);
            break;
        case SfxId::TunnelDig:
            enqueue_locked(160.0f, 28);
            enqueue_locked(0.0f, 15);
            enqueue_locked(130.0f, 32);
            enqueue_locked(0.0f, 15);
            enqueue_locked(190.0f, 25);
            enqueue_locked(110.0f, 40);
            break;
        case SfxId::MenuClick:
            enqueue_locked(880.0f, 18);
            break;
    }
}

void PcSpeaker::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    queue_.clear();
    current_freq_hz_ = 0.0f;
    remaining_seconds_ = 0.0;
    phase_ = 0.0;
}

void PcSpeaker::mix_samples(int16_t* out, size_t count, int sample_rate) {
    if (!out || count == 0) {
        return;
    }

    std::lock_guard<std::mutex> lock(mutex_);

    if (!enabled_ || sample_rate <= 0 || volume_ <= 0.0f) {
        std::memset(out, 0, count * sizeof(int16_t));
        if (!enabled_) {
            queue_.clear();
            current_freq_hz_ = 0.0f;
            remaining_seconds_ = 0.0;
            phase_ = 0.0;
        }
        return;
    }

    const double inv_rate = 1.0 / static_cast<double>(sample_rate);
    const auto amplitude = static_cast<int16_t>(
        std::clamp(volume_, 0.0f, 1.0f) * kMaxSquareAmplitude);

    for (size_t i = 0; i < count; ++i) {
        while (remaining_seconds_ <= 0.0 && !queue_.empty()) {
            const ToneSegment seg = queue_.front();
            queue_.pop_front();
            current_freq_hz_ = seg.freq_hz;
            remaining_seconds_ = static_cast<double>(seg.duration_ms) * 0.001;
            if (current_freq_hz_ <= 0.0f) {
                phase_ = 0.0;
            }
        }

        if (remaining_seconds_ <= 0.0) {
            out[i] = 0;
            current_freq_hz_ = 0.0f;
            phase_ = 0.0;
            continue;
        }

        if (current_freq_hz_ > 0.0f) {
            out[i] = (phase_ < 0.5) ? amplitude : static_cast<int16_t>(-amplitude);
            phase_ += static_cast<double>(current_freq_hz_) * inv_rate;
            if (phase_ >= 1.0) {
                phase_ -= std::floor(phase_);
            }
        } else {
            out[i] = 0;
        }

        remaining_seconds_ -= inv_rate;
    }
}

void PcSpeaker::audio_callback(void* userdata, uint8_t* stream, int len) {
    if (!stream || len <= 0) {
        return;
    }
    auto* speaker = static_cast<PcSpeaker*>(userdata);
    const size_t sample_count = static_cast<size_t>(len) / sizeof(int16_t);
    auto* samples = reinterpret_cast<int16_t*>(stream);
    if (!speaker) {
        std::memset(stream, 0, static_cast<size_t>(len));
        return;
    }
    speaker->mix_samples(samples, sample_count, speaker->sample_rate());
}

void PcSpeaker::mix_samples_static(void* userdata, int16_t* out, size_t count, int sample_rate) {
    if (!out || count == 0) {
        return;
    }
    auto* speaker = static_cast<PcSpeaker*>(userdata);
    if (!speaker) {
        std::memset(out, 0, count * sizeof(int16_t));
        return;
    }
    speaker->mix_samples(out, count, sample_rate);
}

void PcSpeaker::set_enabled(bool enabled) {
    std::lock_guard<std::mutex> lock(mutex_);
    enabled_ = enabled;
    if (!enabled_) {
        queue_.clear();
        current_freq_hz_ = 0.0f;
        remaining_seconds_ = 0.0;
        phase_ = 0.0;
    }
}

bool PcSpeaker::is_enabled() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return enabled_;
}

void PcSpeaker::set_volume(float volume) {
    std::lock_guard<std::mutex> lock(mutex_);
    volume_ = std::clamp(volume, 0.0f, 1.0f);
}

float PcSpeaker::volume() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return volume_;
}

void PcSpeaker::set_sample_rate(int sample_rate) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (sample_rate > 0) {
        sample_rate_ = sample_rate;
    }
}

int PcSpeaker::sample_rate() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return sample_rate_;
}

bool PcSpeaker::is_playing() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return remaining_seconds_ > 0.0 || !queue_.empty();
}

} // namespace openmoraffs
