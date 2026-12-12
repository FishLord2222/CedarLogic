#pragma once
#include "GateLibrary.h"
#include "circuit_file.hpp"
#include "guiGate.h"
#include "guiWire.h"
#include <map>
#include <memory>
#include <string>

std::unique_ptr<guiGate> makeGate(const std::string &name,
                                  unsigned long id = 0);
// Legacy character ROMs omitted PIN_LAYOUT and used a bus. New placements
// explicitly save PINS; both representations address the same eight logic bits.
std::string gatePinLayout(const cl::GateInstance &gate);
const LibraryGate &gateDefinition(const cl::GateInstance &gate, LibraryGate &scratch, std::string *libraryName = nullptr);
std::unique_ptr<guiGate> makeGate(const cl::GateInstance &gate, unsigned long id = 0);
std::string decoderOutputPolarity(const LibraryGate &definition,
                                const cl::GateInstance &gate);
struct DocumentIds {
  std::map<std::string, unsigned long> gates;
  std::map<unsigned long, std::string> gateUuids;
  std::map<std::string, IDType> wires;
  explicit DocumentIds(const cl::CircuitFile &file);
};
