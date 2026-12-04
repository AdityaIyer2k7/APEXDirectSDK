#pragma once

#include "axis.hpp"

#include <array>
#include <yaml-cpp/yaml.h>
#include <pybind11/pybind11.h>

#define NUM_AXES 7

namespace py = pybind11;

namespace APEXDirectSDK::Gantry {
  class Gantry {
    public:
      explicit Gantry(Transport* transport) :
        Ax1(transport), Ay1(transport), Ax2(transport), Ay2(transport),
        Az(transport), Apan(transport), Atilt(transport) {}
      Axis Ax1, Ay1, Ax2, Ay2, Az, Apan, Atilt;
      Axis* axes[NUM_AXES] = {&Ax1, &Ay1, &Ax2, &Ay2, &Az, &Apan, &Atilt};
      int configure(const YAML::Node& config);

      int setMotors(const std::array<bool, NUM_AXES>& motors, int priority = 0);
      int getMotors(std::array<bool, NUM_AXES>& motors) const;

      int setPositions(const std::array<double, NUM_AXES>& positionsUnit, int priority = 0);
      int moveTo(const std::array<double, NUM_AXES>& positionsUnit, int priority = 0);
      int moveBy(const std::array<double, NUM_AXES>& deltaUnit, int priority = 0);
      
      int getPositions(
        std::array<double, NUM_AXES>& encPositions, std::array<double, NUM_AXES>& mtrPositions, int priority = 0);
      int getPositionsRaw(
        std::array<double, NUM_AXES>& encPositions, std::array<double, NUM_AXES>& mtrPositions, int priority = 0);
      int fetchStalled(std::array<bool, NUM_AXES>& stalled);

      static void bindPybind11(py::module_& m);
  };
}
