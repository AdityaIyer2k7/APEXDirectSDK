#include "transport.hpp"

#include <iostream>

#include "parser.hpp"
#include "../errors.h"

using namespace APEXDirectSDK::Gantry;

int ResponseHandle::read(std::string& out) {
  if (!isReady()) return APEXDirectSDK::Errors::EC_NOTREADY;
  std::unique_lock<std::mutex> lock(_rw_mtx);
  out = _response;
  return 0;
}

void ResponseHandle::write(std::string data) {
  std::unique_lock<std::mutex> lock(_rw_mtx);
  _response = data;
  _ready = true;
}



PriorityCommand::PriorityCommand(
  std::string command, int priority,
  ResponseHandle* responseHandle) {
  this->command = command;
  this->priority = priority;
  this->responseHandle = responseHandle;
}

bool PriorityCommand::operator<(const PriorityCommand &rhs) const {
  return this->priority < rhs.priority;
}



int Transport::_executeRW() {
  _exec_thread_running = true;
  
  while (_exec_thread_running) {
    std::unique_lock<std::mutex> lock(_command_mtx);
    _command_cv.wait(lock, [this]{
      return !this->_command_queue.empty();
    });
    PriorityCommand next = _command_queue.top();
    _command_queue.pop();
    std::string command = next.command;
    if (command.size() < 2 || (command.substr(command.size()-2) != "\r\n"))
      command += "\r\n";
    ResponseHandle* rh = next.responseHandle;
    lock.unlock();
    _command_cv.notify_all();
    
    GenericTransport::_send(command);
    
    if (!_exec_thread_running) continue;

    std::string response;
    GenericTransport::_recv_until(response, '>');
    if (rh) rh->write(response);
  }
  return 0;
}

int Transport::connect(std::string ip, std::string service) {
  if (isConnected()) return APEXDirectSDK::Errors::EC_BADINPUT;
  int ret = GenericTransport::connect(ip, service);
  if (ret) return ret;
  ret = _send("\r\n");
  std::string leading;
  GenericTransport::_recv_until(leading, '>');
  _exec_thread = std::thread(&Transport::_executeRW, this);
  _exec_thread->detach();
  return ret;
}

int Transport::disconnect() {
  if (!isConnected())
    return APEXDirectSDK::Errors::EC_BADINPUT | APEXDirectSDK::Errors::EC_NOTREADY;
  GenericTransport::disconnect();
  _exec_thread_running = false;
  return 0;
}

int Transport::addCommand(PriorityCommand pc) {
  if (!isConnected())
    return APEXDirectSDK::Errors::EC_BADINPUT | APEXDirectSDK::Errors::EC_NOTREADY;
  std::unique_lock<std::mutex> lock(_command_mtx);
  _command_cv.wait(lock, []{return true;});
  _command_queue.push(pc);
  lock.unlock();
  _command_cv.notify_all();
  return 0;
}

Transport::~Transport() {
  _exec_thread_running = false;
  _command_queue = {};
  if (isConnected()) GenericTransport::disconnect();
}

std::string Transport::_id_motor(int moduleIdx) const {
  return "a" + std::to_string(2*moduleIdx - 1);
}

std::string Transport::_id_encoder(int moduleIdx) const {
  return "a" + std::to_string(2*moduleIdx);
}

// ============================================================================================

// The below functions wrap Snap2motion commands

int Transport::abort(int moduleIdx, int priority) {
  return addCommand(_id_motor(moduleIdx) + " abt", priority);
}

int Transport::beginMoveBy(int moduleIdx, double positionRev, int priority) {
  return addCommand(_id_motor(moduleIdx) + " bmb " + std::to_string(positionRev), priority);
}

int Transport::beginMoveTo(int moduleIdx, double positionRev, int priority) {
  return addCommand(_id_motor(moduleIdx) + " bmt " + std::to_string(positionRev), priority);
}

int Transport::beginStop(int moduleIdx, int priority) {
  return addCommand(_id_motor(moduleIdx) + " bst", priority);
}

int Transport::setInversion(int moduleIdx, bool civ, int priority) {
  int ec0 = addCommand(_id_motor(moduleIdx) + " civ " + (civ ? "1" : "0"), priority);
  int ec1 = addCommand(_id_encoder(moduleIdx) + " civ " + (civ ? "1" : "0"), priority);

  return ec0 | ec1;
}

int Transport::getInversion(int moduleIdx, bool& civ, int priority) {
  ResponseHandle rh;

  addCommand(_id_motor(moduleIdx) + " civ", priority, &rh);
  while (!rh.isReady()) {;}

  std::string out;
  int ec;
  double value;

  rh.read(out);
  parseResponse(out, ec, value);
  if (ec) return APEXDirectSDK::Errors::EC_WRAPPED | ec;
  civ = bool(value);

  return 0;
}

int Transport::setMtr(int moduleIdx, bool on, int priority) {
  return addCommand(_id_motor(moduleIdx) + " mtr " + (on ? "1" : "0"), priority);
}

int Transport::setCurrent(int moduleIdx, double current, int priority) {
  return addCommand(_id_motor(moduleIdx) + " amp " + std::to_string(current), priority);
}

int Transport::setActualPosition(int moduleIdx, double positionRev, int priority) {
  int ec0 = addCommand(_id_motor(moduleIdx) + " acp " + std::to_string(positionRev), priority);
  int ec1 = addCommand(_id_encoder(moduleIdx) + " acp " + std::to_string(positionRev), priority);
  return ec0 | ec1;
}

int Transport::getActualPosition(int moduleIdx, double& mtrPositionRev, double& encPositionRev, int priority) {
  ResponseHandle mtrResponse, encResponse;

  addCommand(_id_encoder(moduleIdx) + " acp", priority, &mtrResponse);
  addCommand(_id_motor(moduleIdx) + " acp", priority, &encResponse);

  while (!encResponse.isReady() || !mtrResponse.isReady()) {;}

  std::string out;
  int ec;
  double value;

  mtrResponse.read(out);
  parseResponse(out, ec, value);
  if (ec) return APEXDirectSDK::Errors::EC_WRAPPED | ec;
  mtrPositionRev = value;

  encResponse.read(out);
  parseResponse(out, ec, value);
  if (ec) return APEXDirectSDK::Errors::EC_WRAPPED | ec;
  encPositionRev = value;
  
  return 0;
}

int Transport::setCounts(int moduleIdx, int mtrCounts, int encCounts, int priority) {
  int ec0 = addCommand(_id_motor(moduleIdx) + " cpu " + std::to_string(mtrCounts), priority);
  int ec1 = addCommand(_id_encoder(moduleIdx) + " cpu " + std::to_string(encCounts), priority);
  return ec0 | ec1;
}

int Transport::setSpeed(int moduleIdx, double speedRevps, int priority) {
    return addCommand(_id_motor(moduleIdx) + " spd " + std::to_string(speedRevps), priority);

}

int Transport::setAccl(int moduleIdx, double acclRevps2, int priority) {
  int ec0 = addCommand(_id_motor(moduleIdx) + " acl " + std::to_string(acclRevps2), priority);
  int ec1 = addCommand(_id_motor(moduleIdx) + " dcl " + std::to_string(acclRevps2), priority);
  return ec0 | ec1;
}

