#include <juce_dsp/juce_dsp.h>
#include <iostream>
using O=juce::dsp::Oversampling<float>;
int main(){
for(float a:{.05f,.06f,.07f})for(float b:{.1f,.18f,.24f,.30f})for(float db:{90.f,80.f,70.f})for(float d2:{75.f,65.f,55.f}){
O os(2);os.clearOversamplingStages();
os.addOversamplingStage(O::filterHalfBandPolyphaseIIR,a,-db,1.2f*a,-db+10);
os.addOversamplingStage(O::filterHalfBandPolyphaseIIR,b,-d2,1.2f*b,-d2+8);
os.setUsingIntegerLatency(true);os.initProcessing(64);
if(os.getLatencyInSamples()!=4)continue;
std::cout<<a<<" "<<b<<" "<<db<<" "<<d2<<" :";
for(float fold:{0.f,.62f,.46f,.50f,.54f,.58f})for(int bin:{341,1889,3103}){
 constexpr int n=16384;
 juce::AudioBuffer<float> data(2,64);
 std::vector<float> x(n*2);
 for(int j=-n;j<n;j+=64){
 for(int i=0;i<64;i++)data.setSample(0,i,float(.8*sin(juce::MathConstants<double>::twoPi*bin*(i+j)/n)));
 data.clear(1,0,64);
 juce::dsp::AudioBlock<float> block(data);
 auto hi=os.processSamplesUp(block);
 for(int i=0;i<256;i++){
 auto &v=hi.getChannelPointer(0)[i];v=std::tanh(5*v)/1.65f;
 v+=fold*(.28f*std::sin(6*v)-v);
 }
 os.processSamplesDown(block);
 if(j>=0)std::copy_n(data.getReadPointer(0),64,x.data()+j);
 }
 juce::dsp::FFT(14).performFrequencyOnlyForwardTransform(x.data(),true);
 double h=0,r=0;for(int i=1;i<=n/2;i++)(i%bin?r:h)+=double(x[i])*x[i];
 std::cout<<" "<<10*log10(r/h);
}
std::cout<<std::endl;
}
}