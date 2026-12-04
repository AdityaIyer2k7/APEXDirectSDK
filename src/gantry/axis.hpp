#pragma once

#include "transport.hpp"

#include <thread>
#include <atomic>
#include <yaml-cpp/yaml.h>
#include <pybind11/pybind11.h>



namespace py = pybind11;

namespace APEXDirectSDK::Gantry {
  class Axis {
    public:
      Axis(Transport* transport);
      // Config
      int configure(YAML::Node axisConfigYAML);
      bool configured() const;
      int setMotor(bool isOn, int priority = 0);
      bool getMotor() const;
      int setCurrent(double current, int priority = 0);
      double getCurrent() const;
      // Movement
      int getHomePosition(double& homePositionUnit);
      int getPosition(double& encPositionUnit, double& mtrPositionUnit, int priority = 0);
      int setPosition(double positionUnit, int priority = 0);
      int setSpeed(double mtrSpeedUnitps, int priority = 0);
      int setAccl(double mtrAcclUnitps2, int priority = 0);
      int moveTo(double toUnits, int priority = 0);
      int moveBy(double byUnits, int priority = 0);
      int stop(int priority = 127, bool abort = true);
      // Stall
      int stallMonitorStart(double pollRateHz = 5, int priority = 127);
      int stallMonitorEnd();
      int fetchStalled(bool& stalled);
      bool isStallMonitorRunning();
      static void bindPybind11(py::module_& m);
    private:
      // Config
      Transport* _transport;
      int _module_idx = 1;
      bool _configured = false;
      bool _motor_on = false;
      double _current = 0;
      double _unit_per_rev = 1;
      // Movement
      bool _homed = false;
      bool _inverted = false;
      double _home_position_unit = 0;
      double _bound_pos_rev = 0;
      double _bound_neg_rev = 0;
      // Stall
      double _stall_poll_rate_hz = 5;
      std::atomic<bool> _stall_thread_running = false;
      std::atomic<bool> _stalled = false;
      std::thread _stall_thread;
      void _stallMonitorLoop(int priority);
  };
} // namespace APEXDirectSDK::Gantry
