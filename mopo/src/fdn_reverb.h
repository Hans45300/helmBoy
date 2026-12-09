#pragma once

#include <vector>
#include <array>

namespace mopo {

  class FdnReverb {
    public:
      struct Parameters {
        float roomSize   = 0.5f;  // [0.0, 1.0] -> contrôle le RT60 (0.25 s à ~10 s)
        float damping    = 0.5f;  // [0.0, 1.0] -> 0 = brillant, 1 = sombre
        float wetLevel   = 0.33f; // Gain linéaire du signal wet
        float dryLevel   = 0.5f;  // Gain linéaire du signal dry
        float width      = 1.0f;  // [0.0, 1.0] -> largeur stéréo
        float freezeMode = 0.0f;  // >= 0.5f active le gel infini
        float preDelayMs = 0.0f;  // [0.0, 250.0] ms
      };

      FdnReverb();
      ~FdnReverb() = default;

      void setSampleRate(double sample_rate);
      void reset();
      void setParameters(const Parameters& params);

      void processStereo(float* left, float* right, int num_samples);

    private:
      static constexpr int kNumChannels = 8;

      struct DelayLine {
        std::vector<float> buffer;
        int write_index = 0;
        int mask = 0;

        void resize(int min_length);
        void clear();
        inline void write(float sample);
        inline float readLinear(float delay_samples) const;
      };

      struct OnePoleLowpass {
        float z1 = 0.0f;
        void clear() { z1 = 0.0f; }
        inline float process(float input, float coeff) {
          z1 += coeff * (input - z1);
          return z1;
        }
      };

      struct OnePoleHighpass {
        float z1 = 0.0f;
        void clear() { z1 = 0.0f; }
        inline float process(float input, float coeff) {
          z1 += coeff * (input - z1);
          return input - z1;
        }
      };

      void updateDelayLengths();
      void updateDecayGains();

      double sample_rate_ = 44100.0;
      Parameters params_;

      float rt60_seconds_ = 1.5f;
      float damp_coeff_ = 0.5f;
      float hp_coeff_ = 0.01f;
      float pre_delay_samples_ = 0.0f;

      DelayLine pre_delay_;
      OnePoleHighpass input_hpf_;

      std::array<DelayLine, kNumChannels> delays_;
      std::array<OnePoleLowpass, kNumChannels> damp_filters_;
      std::array<float, kNumChannels> base_delay_samples_{};
      std::array<float, kNumChannels> feedback_gains_{};

      // LFOs de modulation subtile pour casser les modes stationnaires
      std::array<double, kNumChannels> lfo_phases_{};
      std::array<double, kNumChannels> lfo_incs_{};
      float lfo_depth_samples_ = 0.0f;
  };

} // namespace mopo
