#pragma once
#include "logic_values.h"
#include <algorithm>
#include <map>
#include <string>
#include <utility>
#include <vector>

// Display transport only. Simulation steps/events are never coalesced.
struct SimulationFrame {
  unsigned long generation = 0;
  TimeType time = 0;
  bool fullState = false;
  unsigned long traceRevision = 0;
  std::map<IDType, StateType> wires;
  std::vector<std::map<IDType,StateType>> samples;
  struct Param { unsigned long gate; std::string name, value; };
  std::vector<Param> params;
  std::string error;
};

inline void mergeSimulationFrames(SimulationFrame &pending, SimulationFrame next) {
  if (pending.generation != next.generation) { pending=std::move(next); return; }
  pending.time=next.time;
  if (next.fullState) { pending.fullState=true; pending.wires=std::move(next.wires); }
  else for (const auto &wire:next.wires) pending.wires[wire.first]=wire.second;
  if (pending.traceRevision != next.traceRevision) pending.samples.clear();
  pending.traceRevision=next.traceRevision;
  for (auto &sample:next.samples) pending.samples.push_back(std::move(sample));
  if (pending.samples.size()>256)
    pending.samples.erase(pending.samples.begin(),pending.samples.end()-256);

  // Keep latest values, sticky pause/error notifications, and reset-before-data
  // ordering. A memory reset invalidates all earlier values for that gate.
  if (!next.params.empty()) {
    using Key=std::pair<unsigned long,std::string>;
    std::map<Key,SimulationFrame::Param> values;
    auto apply=[&](const SimulationFrame::Param &param) {
      if (param.name=="MemoryReset") {
        auto it=values.lower_bound({param.gate,{}});
        while (it!=values.end() && it->first.first==param.gate) {
          if (it->first.second=="PAUSE_SIM") ++it;
          else it=values.erase(it);
        }
      }
      values[{param.gate,param.name}]=param;
    };
    for (const auto &param:pending.params) apply(param);
    for (const auto &param:next.params) apply(param);
    pending.params.clear();
    for (const auto &item:values) if (item.second.name=="MemoryReset") pending.params.push_back(item.second);
    for (const auto &item:values) if (item.second.name!="MemoryReset") pending.params.push_back(item.second);
  }
  if (!next.error.empty()) pending.error=std::move(next.error);
}
