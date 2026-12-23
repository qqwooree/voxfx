// writes per-frame note strengths (12 all + 12 bass, float32) of each file to <file>.fr, prints cents
#include <juce_audio_formats/juce_audio_formats.h>
#include "../../intake/BeatAnalysis.cpp"
int main(int c,char**v){ juce::AudioFormatManager fm; fm.registerBasicFormats();
 for(int i=1;i<c;++i){ std::unique_ptr<juce::AudioFormatReader> r(fm.createReaderFor(juce::File(v[i]))); juce::AudioBuffer<float> a((int)2,(int)r->lengthInSamples); r->read(&a,0,a.getNumSamples(),0,true,true);
  BeatInfo info; const int f=juce::jmax(1,(int)std::round(r->sampleRate/11025.0)); auto x=decimate(a,f); Harmony h; h.run(x,r->sampleRate/f,nullptr); findTuning(h,info);
  std::vector<float> out; 
  for(auto&fr:h.frames){ std::array<double,12> C{},B{}; for(auto&p:fr){ double ov=0; for(auto&q:fr) for(int n=2;n<=8&&q.hz<p.hz;++n) if(std::abs(p.hz/(float)n/q.hz-1.0f)<0.012f) ov=juce::jmax(ov,(double)q.amp/n);
     const double s=semitones(p.hz)-info.cents/100.0,rr=std::round(s),d=std::abs(s-rr); if(ov>=p.amp||rr<24||d>.4) continue; const double g=std::sqrt(p.amp)*(1-ov/p.amp)*std::pow(std::cos(d/.4*juce::MathConstants<double>::halfPi),2.0); auto pc=(size_t)((int)rr%12); C[pc]+=g; if(p.hz<190) B[pc]+=g; }
     for(auto z:C) out.push_back((float)z); for(auto z:B) out.push_back((float)z); }
  juce::File o(juce::String(v[i])+".fr"); o.replaceWithData(out.data(),out.size()*4); std::cout<<info.cents<<"\n"; } }
