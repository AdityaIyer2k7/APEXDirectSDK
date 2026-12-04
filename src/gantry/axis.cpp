
#define KEEP_MACROS_axishpp
#include "axis.hpp"

#undef KEEP_MACROS_axishpp

#include "parser.hpp"
#include "../errors.h"

using namespace APEXDirectSDK::Gantry;

Axis::Axis(Transport* transport) {
  _transport = transport;
  _configured = false;
}



// ============================================================
// Config

int Axis::configure(YAML::Node axisConfigYAML) {
  YAML::Node temp;

  // These settings are required : module#, unit/rev, and current
  if (!getYAMLNodeAs<int>(axisConfigYAML["module_idx"], _module_idx, 0) ||
      !getYAMLNodeAs<double>(axisConfigYAML["unit_per_rev"], _unit_per_rev, 0) ||
      !getYAMLNodeAs<double>(axisConfigYAML["current"], _current, 0)
    ) return APEXDirectSDK::Errors::EC_BADINPUT;
  
  if (_unit_per_rev <= 0) return APEXDirectSDK::Errors::EC_BADINPUT;

  /* These settings are open-ended:
   * - encoder counts
   * - speed and acceleration in revolutions per second(^2), 
   * - coordinate inversion
   * - homing direction
   * - bounds relative to home
   */
  int encoder_counts;
  getYAMLNodeAs<int>(axisConfigYAML["encoder_counts"], encoder_counts, 4000);
  
  double _spd_unitps, _acl_unitps2;
  getYAMLNodeAs<double>(axisConfigYAML["home_position_unit"], _home_position_unit, 0);
  getYAMLNodeAs<double>(axisConfigYAML["speed_unit_per_s"], _spd_unitps, _unit_per_rev);
  getYAMLNodeAs<double>(axisConfigYAML["accel_unit_per_s2"], _acl_unitps2, _unit_per_rev);

  /* Supports a `bounds` node where:
  * bounds: 180        sets bounds [0, 180]
  * bounds: [180]      sets bounds [0, 180]
  * bounds: [-90, 180] sets bounds [-90, 180]
  */
  YAML::Node bounds = axisConfigYAML["bounds"];
  if (bounds) {
    if (bounds.IsScalar()) _bound_pos_rev = bounds.as<double>() / _unit_per_rev;
    if (bounds.IsSequence()) {
      int bounds_given = bounds.size();
      if (bounds_given >= 1) _bound_pos_rev = bounds[bounds_given - 1].as<double>() / _unit_per_rev;
      if (bounds_given == 2) _bound_neg_rev = bounds[0].as<double>() / _unit_per_rev;
    } 
  }
  
  getYAMLNodeAs<bool>(axisConfigYAML["inverted"], _inverted, false);

  // Send config commands
  _transport->setCounts(_module_idx, 51200, encoder_counts, 130);
  _transport->setInversion(_module_idx, _inverted, 129);
  _configured = true;

  setCurrent(_current, 129);
  
  setPosition(0, 128);
  setSpeed(_spd_unitps, 128);
  setAccl(_acl_unitps2, 128);

  return 0;
}

bool Axis::configured() const {
  return _configured;
}

int Axis::setMotor(bool isOn, int priority) {
  if (!_configured) return APEXDirectSDK::Errors::EC_NOTREADY;
  
  // int casting is more elegant, but less readable; please don't use it.
  _motor_on = isOn;
  return _transport->setMtr(_module_idx, _motor_on, priority);  
}

bool Axis::getMotor() const {
  return _motor_on;
}

int Axis::setCurrent(double current, int priority) {
  if (!_configured) return APEXDirectSDK::Errors::EC_NOTREADY;

  _current = current;
  return _transport->setCurrent(_module_idx, current, priority);
}

double Axis::getCurrent() const {
  return _current;
}



// ============================================================
// Movement

int Axis::getHomePosition(double& homePositionUnit) {
  if (!_configured) return APEXDirectSDK::Errors::EC_NOTREADY;

  homePositionUnit = _home_position_unit;
  return 0;
}

int Axis::getPosition(double &encPositionUnit, double &mtrPositionUnit, int priority) {
  if (!_configured || !_homed) return APEXDirectSDK::Errors::EC_NOTREADY;

  int ec = _transport->getActualPosition(_module_idx, mtrPositionUnit, encPositionUnit, priority);
  if (ec) return ec;

  encPositionUnit *= _unit_per_rev;
  mtrPositionUnit *= _unit_per_rev;

  return 0;
}

int Axis::setPosition(double positionUnit, int priority) {
  if (!_configured) return APEXDirectSDK::Errors::EC_NOTREADY;
  
  _homed = true;
  return _transport->setActualPosition(_module_idx, positionUnit / _unit_per_rev, priority);
}

int Axis::setSpeed(double mtrSpeedUnitps, int priority) {
  if (!_configured) return APEXDirectSDK::Errors::EC_NOTREADY;

  return _transport->setSpeed(_module_idx, mtrSpeedUnitps / _unit_per_rev, priority);
}

int Axis::setAccl(double mtrAcclUnitps2, int priority) {
  if (!_configured) return APEXDirectSDK::Errors::EC_NOTREADY;

  return _transport->setAccl(_module_idx, mtrAcclUnitps2 / _unit_per_rev, priority);
}

int Axis::moveTo(double toUnit, int priority) {
  if (!_configured || !_motor_on || !_homed) return APEXDirectSDK::Errors::EC_NOTREADY;

  double toRevs = toUnit / _unit_per_rev;

  if (toRevs < _bound_neg_rev || toRevs > _bound_pos_rev)
    return APEXDirectSDK::Errors::EC_BADINPUT;

  return _transport->beginMoveTo(_module_idx, toRevs, priority);
}

int Axis::moveBy(double byUnit, int priority) {
  if (!_configured || !_motor_on) return APEXDirectSDK::Errors::EC_NOTREADY;

  double byRevs = byUnit / _unit_per_rev;
  
  return _transport->beginMoveBy(_module_idx, byRevs, priority);
}

int Axis::stop(int priority, bool abort) {
  return (abort ? _transport->abort(_module_idx, priority) : _transport->beginStop(_module_idx, priority));
}



// ============================================================
// Stall

bool Axis::isStallMonitorRunning() {
  return _stall_thread_running;
}

int Axis::fetchStalled(bool &stalled) {
  if (!_configured || !_stall_thread_running) return APEXDirectSDK::Errors::EC_NOTREADY;
  stalled = _stalled;
  return 0;
}

int Axis::stallMonitorStart(double pollRateHz, int priority) {
  if (!_configured) return APEXDirectSDK::Errors::EC_NOTREADY;
  if (_stall_thread_running || pollRateHz <= 0.0f) return APEXDirectSDK::Errors::EC_BADINPUT;
  
  _stall_poll_rate_hz = pollRateHz;
  _stall_thread_running = true;
  _stall_thread = std::thread(&Axis::_stallMonitorLoop, this, priority);
  _stall_thread.detach();

  return 0;
}

int Axis::stallMonitorEnd() {
  if (!_stall_thread_running) return APEXDirectSDK::Errors::EC_NOTREADY;

  _stall_thread_running = false;
  return 0;
}

void Axis::_stallMonitorLoop(int priority) {
  const double STALL_TOLERANCE_REV = 0.01;

  auto period = std::chrono::milliseconds(
    static_cast<long long>(1000.0 / _stall_poll_rate_hz));

  while (_stall_thread_running) {
    double encPosition, mtrPosition;
    int ec = _transport->getActualPosition(_module_idx, mtrPosition, encPosition, priority);

    if (!ec) {
      _stalled = std::abs(encPosition - mtrPosition) > STALL_TOLERANCE_REV;
    }

    std::this_thread::sleep_for(period);
  }
}

void Axis::bindPybind11(py::module_ &m) {
  // #define BIND_PROPERTY(T, prop) \
  //   .def_property("_" #prop, &Axis::get_##prop, &Axis::set_##prop)
  
  py::class_<Axis>(m, "Axis")
    .def(py::init<Transport*>())
    .def("configure", [](Axis& axis, std::string yaml_config) {
      return axis.configure(YAML::Load(yaml_config));
    }, py::arg("yaml_config"))
    .def_property_readonly("configured", &Axis::configured)
    .def("setMotor", &Axis::setMotor, py::arg("isOn"), py::arg("priority") = 0)
    .def("getMotor", &Axis::getMotor)
    .def("setCurrent", &Axis::setCurrent, py::arg("current"), py::arg("priority") = 0)
    .def("getCurrent", &Axis::getCurrent)
    .def("moveTo", &Axis::moveTo, py::arg("toUnit"), py::arg("priority") = 0, "Move to commanded units")
    .def("moveBy", &Axis::moveBy, py::arg("byUnit"), py::arg("priority") = 0, "Move by commanded units")
    .def("stop", &Axis::stop, py::arg("priority") = 127, py::arg("abort") = true, "Stop or abort commands")
    .def("getPosition", [](Axis& axis, int priority){
      double encPosition, mtrPosition;
      int ec = axis.getPosition(encPosition, mtrPosition, priority);
      return std::make_tuple(ec, encPosition, mtrPosition);
    }, py::arg("priority") = 0, "Gets current position readings of encoder and motor, returns (ec, encPositionUnits, mtrPositionUnits)")
    .def("setPosition", &Axis::setPosition, py::arg("positionUnit"), py::arg("priority") = 0, "Forces position of motor and encoder; NOT THE SAME AS MOVEMENT!")
    .def("stallMonitorStart", &Axis::stallMonitorStart, py::arg("pollRateHz") = 5, py::arg("priority") = 0, "Start stall monitoring")
    .def("stallMonitorEnd", &Axis::stallMonitorEnd, "End stall monitoring")
    .def_property_readonly("stalled", [](Axis& axis){
      bool stalled;
      int ec = axis.fetchStalled(stalled);
      return std::make_tuple(ec, stalled);
    }, "Gets the stall state")
    .def_property_readonly("stallMonitorRunning", &Axis::isStallMonitorRunning)
    // RUN_MACRO_ON_PROP_LIST(BIND_PROPERTY)
    ;
  // #undef BIND_PROPERTY
}
