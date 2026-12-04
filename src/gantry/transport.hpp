#pragma once

#include "generictransport.hpp"

#include <optional>
#include <thread>
#include <mutex>
#include <queue>
#include <string>

namespace APEXDirectSDK::Gantry {
  class ResponseHandle {
    public:
      ResponseHandle() = default;
      bool isReady() const
      { return _ready; };
      int read(std::string& out);
      void write(std::string data);
    private:
      std::atomic<bool> _ready = false;
      std::mutex _rw_mtx;
      std::string _response;
  };

  typedef struct PriorityCommand {
    std::string command;
    int priority;
    ResponseHandle* responseHandle;
    PriorityCommand(std::string command, int priority, ResponseHandle* responseHandle = nullptr);
    bool operator<(const PriorityCommand &rhs) const;
  } PriorityCommand;
  
  class Transport : public GenericTransport {
    public:
      int connect(std::string ip, std::string service);
      int connect(std::string ip, int service)
      { return connect(ip, std::to_string(service)); }

      int disconnect();

      int addCommand(PriorityCommand pc);
      int addCommand(std::string command, int priority = 0, ResponseHandle* responseHandle = nullptr)
      { return addCommand(PriorityCommand(command, priority, responseHandle)); }

      int abort(int moduleIdx, int priority = 0);
      int beginMoveBy(int moduleIdx, double positionRev, int priority = 0);
      int beginMoveTo(int moduleIdx, double positionRev, int priority = 0);
      int beginStop(int moduleIdx, int priority = 0);
      int setInversion(int moduleIdx, bool civ, int priority = 0);
      int getInversion(int moduleIdx, bool& civ, int priority = 0);
      int setMtr(int moduleIdx, bool on, int priority = 0);
      int setCurrent(int moduleIdx, double current, int priority = 0);
      int setActualPosition(int moduleIdx, double positionRev, int priority = 0);
      int getActualPosition(int moduleIdx, double& mtrPositionRev, double& encPositionRev, int priority = 0);
      int setCounts(int moduleIdx, int mtrCounts, int encCounts, int priority = 0);
      int setSpeed(int moduleIdx, double speedRevps, int priority = 0);
      int setAccl(int moduleIdx, double acclRevps2, int priority = 0);
      
      ~Transport();
    private:
      std::string _id_motor(int moduleIdx) const;
      std::string _id_encoder(int moduleIdx) const;
      int recv(std::string& out) { return GenericTransport::_recv(out); }
      std::atomic<bool> _exec_thread_running = false;
      std::mutex _command_mtx;
      std::condition_variable _command_cv;
      std::priority_queue<PriorityCommand> _command_queue;
      int _executeRW();
      std::optional<std::thread> _exec_thread;
  };
}
