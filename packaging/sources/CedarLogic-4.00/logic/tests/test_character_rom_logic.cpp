#include <doctest/doctest.h>
#include "logic_circuit.h"
#include "character_glyphs.h"
namespace {
void settle(Circuit& c){for(int i=0;i<5;++i){ID_SET<IDType> changed;c.step(&changed);}}
}
TEST_CASE("Character ROM font encoding is bounded and transactional"){
 auto f=cl::glyph::defaults(),parsed=f;f[255]=cl::glyph::maximum;CHECK(cl::glyph::decode(cl::glyph::encode(f),parsed));CHECK(parsed==f);
 for(auto text:{"","1,2","DEFAULT,","9999999999999", "-1"}){CHECK_FALSE(cl::glyph::decode(text,parsed));CHECK(parsed==f);}
 CHECK(cl::glyph::decode("DEFAULT",parsed));CHECK(parsed==cl::glyph::defaults());CHECK(parsed[65]==0x3cf);CHECK(parsed[97]==parsed[65]);CHECK(parsed[32]==0);CHECK(parsed[46]==65536);
}
TEST_CASE("Character ROM evaluates every address and both polarities, including live font edits"){
 Circuit c;auto rom=c.newGate("CHARACTER_ROM"),driver=c.newGate("DRIVER");c.setGateParameter(driver,"OUTPUT_BITS","8");
 IDType outputs[17],inputs[8];for(int i=0;i<8;++i){inputs[i]=c.newWire();c.connectGateOutput(driver,"OUT_"+std::to_string(i),inputs[i]);c.connectGateInput(rom,"CHAR_"+std::to_string(i),inputs[i]);}
 for(int i=0;i<17;++i){outputs[i]=c.newWire();c.connectGateOutput(rom,i==16?"DP":"SEG_"+std::to_string(i),outputs[i]);}
 auto expect=[&](uint32_t mask){settle(c);for(int i=0;i<17;++i)CHECK(c.getWireState(outputs[i])==((mask&(1u<<i))?ONE:ZERO));};
 for(auto mode:{"HIGH","LOW"}){c.setGateParameter(rom,"OUTPUT_POLARITY",mode);for(unsigned code=0;code<256;++code){c.setGateParameter(driver,"OUTPUT_NUM",std::to_string(code));expect(cl::glyph::defaults()[code]^(std::string(mode)=="LOW"?cl::glyph::maximum:0u));}}
 c.setGateParameter(rom,"OUTPUT_POLARITY","HIGH");auto f=cl::glyph::defaults();f[255]=0x10001;c.setGateParameter(rom,"GLYPH_DATA",cl::glyph::encode(f));expect(0x10001);c.setGateParameter(rom,"GLYPH_DATA","DEFAULT");expect(0);
 c.disconnectGateInput(rom,"CHAR_0");settle(c);for(auto output:outputs)CHECK(c.getWireState(output)==UNKNOWN);
}
