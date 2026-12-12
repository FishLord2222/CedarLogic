#pragma once
#include <array>
#include <cstdint>
#include <string>
// Logical segments, independent of electrical polarity. Bit 16 is DP.
namespace cl { namespace glyph {
using Font = std::array<uint32_t,256>;
constexpr uint32_t maximum=0x1ffff;
inline const std::array<const char*,17>& names() {
  static const std::array<const char*,17> n={{"A1","A2","B","C","D1","D2","E","F","G1","G2","H","J","K","L","M","N","DP"}}; return n;
}
// Return a value: the engine uses C++11 and the app C++17. Avoid a shared
// inline const static with different constant-initialization rules between them.
inline Font defaults() {
    Font f{};
    const uint32_t A=3,B=4,C=8,D=48,E=64,F=128,G=768,H=1024,J=2048,K=4096,L=8192,M=16384,N=32768,DP=65536;
    const uint32_t digits[]={A|B|C|D|E|F|K|L,B|C,A|B|G|E|D,A|B|G|C|D,F|G|B|C,A|F|G|C|D,A|F|G|C|D|E,A|B|C,A|B|C|D|E|F|G,A|B|C|D|F|G};
    for(unsigned i=0;i<10;++i) f['0'+i]=digits[i];
    const uint32_t letters[]={A|B|C|E|F|G,2|B|C|32|512|J|M,A|F|E|D,2|B|C|32|J|M,A|F|G|E|D,A|F|G|E,A|F|E|D|C|512,F|E|G|B|C,A|D|J|M,B|C|D|E,F|E|256|K|N,F|E|D,F|E|B|C|H|K,F|E|B|C|H|N,A|B|C|D|E|F,A|F|E|G|B,A|B|C|D|E|F|N,A|F|E|G|B|N,A|F|G|C|D,A|J|M,F|E|B|C|D,F|E|K|L,F|E|B|C|L|N,H|K|L|N,H|K|M,A|K|L|D};
    for(unsigned i=0;i<26;++i) f['A'+i]=f['a'+i]=letters[i];
    f['-']=G;f['_']=D;f['+']=G|J|M;f['=']=G|D;f['*']=G|H|J|K|L|M|N;
    f['/']=K|L;f['\\']=H|N;f['.']=DP;f['!']=J|DP;f['?']=A|B|512|M|DP;
    f['[']=1|F|E|16;f[']']=2|B|C|32;f['(']=H|L;f[')']=K|N;
    f['<']=K|N;f['>']=H|L;f['\'']=K;f['"']=F|B;f[',']=L;f[':']=J|M;
    return f;
}
inline std::string encode(const Font& f) {
  std::string out;out.reserve(1600);
  for(unsigned i=0;i<f.size();++i){if(i)out+=',';out+=std::to_string(f[i]);}return out;
}
inline bool decode(const std::string& text,Font& result) {
  if(text=="DEFAULT"){result=defaults();return true;}
  if(text.empty()||text.size()>2048)return false;
  Font parsed{};size_t pos=0;
  for(unsigned i=0;i<parsed.size();++i){
    if(pos==text.size()||text[pos]<'0'||text[pos]>'9')return false;
    uint32_t n=0;unsigned digits=0;
    while(pos<text.size()&&text[pos]>='0'&&text[pos]<='9'){
      if(++digits>6)return false;n=n*10+unsigned(text[pos++]-'0');if(n>maximum)return false;
    }
    parsed[i]=n;
    if(i<255){if(pos==text.size()||text[pos++]!=',')return false;}
  }
  if(pos!=text.size())return false;result=parsed;return true;
}
}}
