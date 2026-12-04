
#include "gantry.hpp"

#include <pybind11/stl.h>

using namespace APEXDirectSDK::Gantry;

int Gantry::configure(const YAML::Node& config) {
    int ec;
    if (ec = Ax1.configure(config["x1"])) return ec;
    if (ec = Ay1.configure(config["y1"])) return ec;
    if (ec = Ax2.configure(config["x2"])) return ec;
    if (ec = Ay2.configure(config["y2"])) return ec;
    if (ec = Az.configure(config["z"])) return ec;
    if (ec = Apan.configure(config["pan"])) return ec;
    if (ec = Atilt.configure(config["tilt"])) return ec;
    return 0;
}

int Gantry::setMotors(const std::array<bool, NUM_AXES>& motors, int priority) {
    for (int i = 0; i < NUM_AXES; ++i) {
        int ec;
        if (ec = axes[i]->setMotor(motors[i], priority)) return ec;
    }
    return 0;
}

int Gantry::getMotors(std::array<bool, NUM_AXES>& motors) const {
    for (int i = 0; i < NUM_AXES; ++i) {
        motors[i] = axes[i]->getMotor();
    }
    return 0;
}

int Gantry::setPositions(const std::array<double, NUM_AXES>& positionsUnit, int priority) {
    for (int i = 0; i < NUM_AXES; ++i) {
        int ec;
        double homePositionUnit;
        if (ec = axes[i]->getHomePosition(homePositionUnit)) return ec;
        if (ec = axes[i]->setPosition(positionsUnit[i] - homePositionUnit, priority)) return ec;
    }
    return 0;
}

int Gantry::moveTo(const std::array<double, NUM_AXES>& positionsUnit, int priority) {
    for (int i = 0; i < NUM_AXES; ++i) {
        int ec;
        double homePositionUnit;
        if (ec = axes[i]->getHomePosition(homePositionUnit)) return ec;
        if (ec = axes[i]->moveTo(positionsUnit[i] - homePositionUnit, priority)) return ec;
    }
    return 0;
}

int Gantry::moveBy(const std::array<double, NUM_AXES>& deltaUnit, int priority) {
    for (int i = 0; i < NUM_AXES; ++i) {
        int ec;
        if (ec = axes[i]->moveBy(deltaUnit[i], priority)) return ec;
    }
    return 0;
}

int Gantry::getPositions(std::array<double, NUM_AXES>& encPositions,
                            std::array<double, NUM_AXES>& mtrPositions, int priority) {
    int ec;
    double homePositionUnit;
    if (ec = getPositionsRaw(encPositions, mtrPositions, priority)) return ec;
    for (int i = 0; i < NUM_AXES; ++i) {
        if (ec = axes[i]->getHomePosition(homePositionUnit)) return ec;
        encPositions[i] += homePositionUnit;
        mtrPositions[i] += homePositionUnit;
    }
    return 0;
}

int Gantry::getPositionsRaw(std::array<double, NUM_AXES>& encPositions,
                            std::array<double, NUM_AXES>& mtrPositions, int priority) {
    int ec;
    for (int i = 0; i < NUM_AXES; ++i) {
        if (ec = axes[i]->getPosition(encPositions[i], mtrPositions[i], priority))
            return ec;
    }
    return 0;
}

int Gantry::fetchStalled(std::array<bool, NUM_AXES>& stalled) {
    int ec;
    for (int i = 0; i < NUM_AXES; ++i) {
        if (ec = axes[i]->fetchStalled(stalled[i])) return ec;
    }
    return 0;
}

void Gantry::bindPybind11(py::module_& m) {
    py::class_<Gantry>(m, "Gantry")
        .def(py::init<Transport*>(), py::arg("transport"))
        .def("configure", [](Gantry& gantry, std::string yaml_config) {
            return gantry.configure(YAML::Load(yaml_config));
        }, py::arg("yaml_config"))
        .def("setMotors", &Gantry::setMotors,
             py::arg("motors"), py::arg("priority") = 0)
        .def("getMotors", [](Gantry& gantry) {
            std::array<bool, NUM_AXES> motors;
            int ec = gantry.getMotors(motors);
            return std::make_tuple(ec, motors);
        })
        .def("setPositions", &Gantry::setPositions,
             py::arg("positionsUnit"), py::arg("priority") = 0)
        .def("moveTo", &Gantry::moveTo,
             py::arg("positionsUnit"), py::arg("priority") = 0)
        .def("moveBy", &Gantry::moveBy,
             py::arg("deltaUnit"), py::arg("priority") = 0)
        .def("getPositions", [](Gantry& gantry, int priority) {
            std::array<double, NUM_AXES> encPositions;
            std::array<double, NUM_AXES> mtrPositions;
            int ec = gantry.getPositions(encPositions, mtrPositions, priority);
            return std::make_tuple(ec, encPositions, mtrPositions);
        }, py::arg("priority") = 0)
        .def("getPositionsRaw", [](Gantry& gantry, int priority) {
            std::array<double, NUM_AXES> encPositions;
            std::array<double, NUM_AXES> mtrPositions;
            int ec = gantry.getPositionsRaw(encPositions, mtrPositions, priority);
            return std::make_tuple(ec, encPositions, mtrPositions);
        }, py::arg("priority") = 0)
        .def("fetchStalled", [](Gantry& gantry) {
            std::array<bool, NUM_AXES> stalled;
            int ec = gantry.fetchStalled(stalled);
            return std::make_tuple(ec, stalled);
        })
        .def_property_readonly("stalled", [](Gantry& gantry) {
            std::array<bool, NUM_AXES> stalled;
            int ec = gantry.fetchStalled(stalled);
            return std::make_tuple(ec, stalled);
        }, "Gets the stall state for all axes")
        .def_readonly("Ax1", &Gantry::Ax1)
        .def_readonly("Ay1", &Gantry::Ay1)
        .def_readonly("Ax2", &Gantry::Ax2)
        .def_readonly("Ay2", &Gantry::Ay2)
        .def_readonly("Az", &Gantry::Az)
        .def_readonly("Apan", &Gantry::Apan)
        .def_readonly("Atilt", &Gantry::Atilt);
}