#pragma once

#include <vector>
#include <cstdint>

namespace mopo {

  class DattoroReverb {
    public:
      struct Parameters {
        float roomSize   = 0.5f;  // [0.0, 1.0] -> contrôle le decay
        float damping    = 0.5f;  // [0.0, 1.0] -> 0 = brillant, 1 = sombre
        float wetLevel   = 0.33f; // Gain linéaire du signal wet
        float dryLevel   = 0.5f;  // Gain linéaire du signal dry
        float width      = 1.0f;  // [0.0, 1.0] -> largeur stéréo
        float freezeMode = 0.0f;  // >= 0.5f active le gel infini
        float preDelayMs = 0.0f;  // [0.0, 250.0] ms (optionnel)
      };

      DattoroReverb();
      ~DattoroReverb() = default;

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
        inline float read(int delay_samples) const;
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

      void updateDelayLengths();

      double sample_rate_ = 44100.0;
      Parameters params_;

      // Paramètres internes lissés / calculés
      float decay_ = 0.5f;
      float damp_coeff_ = 0.5f;
      float input_bandwidth_ = 0.9995f;
      float pre_delay_samples_ = 0.0f;

      // Éléments DSP du réseau de Dattorro
      DelayLine pre_delay_;
      OnePoleLowpass input_lpf_;

      // 4 diffuseurs d'entrée (Allpass en série)
      AllpassFilter in_apf_[4];
      float in_apf_len_[4] = { 0.0f };

      // Tank en figure de 8 (2 branches croisées)
      AllpassFilter tank_apf1_[2];
      AllpassFilter tank_apf2_[2];
      DelayLine tank_delay1_[2];
      DelayLine tank_delay2_[2];
      OnePoleLowpass tank_lpf_[2];

      float tank_apf1_len_[2] = { 0.0f };
      float tank_apf2_len_[2] = { 0.0f };
      float tank_delay1_len_[2] = { 0.0f };
      float tank_delay2_len_[2] = { 0.0f };

      // Taps de sortie stéréo (14 prises au total selon Dattorro 1997)
      float out_taps_l_[7] = { 0.0f };
      float out_taps_r_[7] = { 0.0f };

      // État de rétroaction entre les deux branches du tank
      float tank_state_[2] = { 0.0f, 0.0f };

      // LFOs de modulation interne du tank
      double lfo_phase_[2] = { 0.0, 0.25 };
      double lfo_inc_[2] = { 0.0, 0.0 };
      float lfo_depth_samples_ = 0.0f;
  };

} // namespace mopo
