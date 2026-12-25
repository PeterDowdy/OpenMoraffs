#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <mutex>

namespace openmoraffs {

enum class SfxId : uint8_t {
    Step = 0,
    Bump,
    Door,
    Ladder,
    Attack,
    Hit,
    Miss,
    MonsterHit,
    SpellCast,
    Heal,
    LevelUp,
    ShopBuy,
    Death,
    TunnelDig,
    MenuClick,
};

// Pure-C++ retro PC speaker square-wave synthesizer (zero SDL dependency).
// Thread-safe for use from an audio callback thread.
class PcSpeaker {
public:
    PcSpeaker() = default;

    // Queue a single tone segment. freq_hz <= 0 queues silence (a rest).
    void play_tone(float freq_hz, int duration_ms);

    // Queue a predefined retro PC-speaker sound effect sequence.
    void play_sfx(SfxId sfx);

    // Clear any queued and currently playing tones.
    void clear();

    // Synthesize `count` mono signed 16-bit PCM samples into `out`.
    void mix_samples(int16_t* out, size_t count, int sample_rate);

    // Static-friendly callback matching SDL_AudioCallback signature
    // (void* userdata, uint8_t* stream, int len) using configured sample_rate().
    static void audio_callback(void* userdata, uint8_t* stream, int len);

    // Static-friendly helper when caller specifies sample_rate explicitly.
    static void mix_samples_static(void* userdata, int16_t* out, size_t count, int sample_rate);

    void set_enabled(bool enabled);
    bool is_enabled() const;

    void set_volume(float volume);
    float volume() const;

    void set_sample_rate(int sample_rate);
    int sample_rate() const;

    bool is_playing() const;

private:
    struct ToneSegment {
        float freq_hz = 0.0f;
        int duration_ms = 0;
    };

    void enqueue_locked(float freq_hz, int duration_ms);

    static constexpr size_t kMaxQueuedSegments = 64;

    mutable std::mutex mutex_;
    std::deque<ToneSegment> queue_;
    float current_freq_hz_ = 0.0f;
    double remaining_seconds_ = 0.0;
    double phase_ = 0.0;

    bool enabled_ = true;
    float volume_ = 0.5f;
    int sample_rate_ = 44100;
};

} // namespace openmoraffs
