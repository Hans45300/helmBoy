#pragma once

#include <vector>

namespace mopo {

  class ShimmerReverb {
    public:
      struct Parameters {
        float roomSize      = 0.5f;  // [0.0, 1.0] -> contrôle le decay de la queue
        float damping       = 0.5f;  // [0.0, 1.0] -> 0 = cristallin, 1 = doux/feutré
        float wetLevel      = 0.33f; // Gain linéaire du signal wet
        float dryLevel      = 0.5f;  // Gain linéaire du signal dry
        float width         = 1.0f;  // [0.0, 1.0] -> largeur stéréo
        float freezeMode    = 0.0f;  // >= 0.5f active le gel infini
        float shimmerAmount = 0.45f; // [0.0, 1.0] -> quantité d'octave supérieure injectée
        float preDelayMs    = 0.0f;  // [0.0, 250.0] ms
      };

      ShimmerReverb();
      ~ShimmerReverb() = default;

      void setSampleRate(double sample_rate);
      void reset();
      void setParameters(const Parameters& params);

      void processStereo(float* left, float* right, int num_samples);

    private:

      struct DelayLine {
        std::vector<float> buffer;
        int write_index = 0;
        int mask = 0;

        void resize(int min_length);
        void clear();
        inline void write(float sample);
        inline float readLinear(float delay_samples) const;
      };

      struct AllpassFilter {
        DelayLine delay;
        float gain = 0.5f;

        void resize(int min_length);
        void clear();
        inline float process(float input, float delay_samples);
      };

      struct OnePoleLowpass {
        float z1 = 0.0f;
        void clear() { z1 = 0.0f; }
        inline float process(float input, float coeff) {
          z1 += coeff * (input - z1);
          return z1;
        }
      };

      OnePoleLowpass shimmer_lpf_[2];
      float shimmer_dc_x1_[2] = { 0.0f, 0.0f };
      float shimmer_dc_y1_[2] = { 0.0f, 0.0f };

      // Pitch-shifter +1 octave (+12 demi-tons) sans artefact par double tête en fondu croisé
      struct OctavePitchShifter {
        DelayLine delay;
        float phase = 0.0f;
        float window_samples = 2048.0f;
        float phase_inc = 0.0f;

        void setup(double sample_rate);
        void clear();
        inline float process(float input);
      };

      void updateDelayLengths();

      double sample_rate_ = 44100.0;
      Parameters params_;

      float decay_ = 0.5f;
      float damp_coeff_ = 0.5f;
      float input_bandwidth_ = 0.9995f;
      float pre_delay_samples_ = 0.0f;

      DelayLine pre_delay_;
      OnePoleLowpass input_lpf_;

      AllpassFilter in_apf_[4];
      float in_apf_len_[4] = { 0.0f };

      AllpassFilter tank_apf1_[2];
      AllpassFilter tank_apf2_[2];
      DelayLine tank_delay1_[2];
      DelayLine tank_delay2_[2];
      OnePoleLowpass tank_lpf_[2];
      OctavePitchShifter pitch_shifter_[2];

      float tank_apf1_len_[2] = { 0.0f };
      float tank_apf2_len_[2] = { 0.0f };
      float tank_delay1_len_[2] = { 0.0f };
      float tank_delay2_len_[2] = { 0.0f };

      float out_taps_l_[7] = { 0.0f };
      float out_taps_r_[7] = { 0.0f };

      float tank_state_[2] = { 0.0f, 0.0f };

      double lfo_phase_[2] = { 0.0, 0.25 };
      double lfo_inc_[2] = { 0.0, 0.0 };
      float lfo_depth_samples_ = 0.0f;
  };

} // namespace mopo
