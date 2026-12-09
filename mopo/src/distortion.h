#pragma once

/**
 * @file distortion.h
 * @brief Modules de distorsion (clip, fold, tube, lo-fi, rectifier) avec oversampling 2x.
 */

#include "processor.h"
#include <array>

namespace mopo {

  /**
   * @brief Processeur de distorsion audio avec plusieurs modes analogiques et numériques.
   */
  class Distortion : public Processor {
    public:
      /// Énumération des entrées du processeur Distortion
      enum class Inputs {
        Audio,
        On,
        Type,
        Drive,
        Mix,
        Tone,
        NumInputs
      };

      /// Types de distorsion disponibles
      enum class Type {
        SoftClip,
        HardClip,
        LinearFold,
        SinFold,
        Tube,
        Cubic,
        Rectifier,
        BitCrush,
        Downsample,
        NumTypes
      };

      Distortion();
      ~Distortion() override = default;

      [[nodiscard]] Processor* clone() const override {
        return new Distortion(*this);
      }

      void process() override;

    private:
      struct AllPassStage {
        double x1 = 0.0;
        double y1 = 0.0;
      };

      struct Oversampler2x {
        std::array<AllPassStage, 2> up_a_{};
        std::array<AllPassStage, 2> up_b_{};
        std::array<AllPassStage, 2> down_a_{};
        std::array<AllPassStage, 2> down_b_{};
        double down_delay_ = 0.0;

        static double processAllPass(AllPassStage& stage, double x, double c);
        void upsample(double in, double& out0, double& out1);
        double downsample(double in0, double in1);
        void reset();
      };

      void processSoftClip();
      void processHardClip();
      void processLinearFold();
      void processSinFold();
      void processTube();
      void processCubic();
      void processRectifier();
      void processBitCrush();
      void processDownsample();

      template <typename DistortFn>
      void applyOversampledDistortion(DistortFn&& distort_fn);

      template <typename DistortFn>
      void applyDirectDistortion(DistortFn&& distort_fn);

      double last_mix_ = 0.0;
      double last_drive_ = 0.0;
      double last_tone_ = 1.0;
      double tone_state_ = 0.0;

      // État interne pour le mode Downsample (Sample & Hold)
      double hold_sample_ = 0.0;
      double hold_phase_ = 0.0;

      Oversampler2x oversampler_{};
  };

} // namespace mopo
