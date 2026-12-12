#include "logic_gate.h"
Gate_CHARACTER_ROM::Gate_CHARACTER_ROM(){declareInputBus("CHAR",8);declareOutputBus("SEG",16);declareOutput("DP");}
void Gate_CHARACTER_ROM::gateProcess(){
  const auto address=getInputBusState("CHAR");unsigned code=0;
  for(unsigned i=0;i<address.size();++i){
    if(address[i]!=ZERO && address[i]!=ONE){setOutputBusState("SEG",vector<StateType>(16,UNKNOWN));setOutputState("DP",UNKNOWN);return;}
    if(address[i]==ONE)code|=1u<<i;
  }
  const auto word=font[code]^(low?cl::glyph::maximum:0u);
  vector<StateType> bits(16);for(unsigned i=0;i<16;++i)bits[i]=(word&(1u<<i))?ONE:ZERO;
  setOutputBusState("SEG",bits);setOutputState("DP",(word&(1u<<16))?ONE:ZERO);
}
bool Gate_CHARACTER_ROM::setParameter(string name,string value){
  if(name=="GLYPH_DATA")return cl::glyph::decode(value,font);
  if(name=="OUTPUT_POLARITY"){if(value!="LOW"&&value!="HIGH")return false;low=value=="LOW";return true;}
  return Gate::setParameter(name,value);
}
string Gate_CHARACTER_ROM::getParameter(string name){
  if(name=="GLYPH_DATA")return font==cl::glyph::defaults()?"DEFAULT":cl::glyph::encode(font);
  if(name=="OUTPUT_POLARITY")return low?"LOW":"HIGH";
  return Gate::getParameter(name);
}
