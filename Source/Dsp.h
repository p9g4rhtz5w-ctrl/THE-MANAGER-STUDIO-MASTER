#pragma once
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>

struct Biquad {
    double b0=1,b1=0,b2=0,a1=0,a2=0,z1=0,z2=0;
    double run(double x) { double y=b0*x+z1; z1=b1*x-a1*y+z2; z2=b2*x-a2*y; return y; }
};

struct Readings {
    std::atomic<float> momentary{-100}, shortTerm{-100}, integrated{-100}, truePeak{-100},
        peak{-100}, psr{0}, corr{0}, balance{0}, width{0};
    std::atomic<int> clips{0};
};

// Medición BS.1770 (estéreo/mono). Sin asignaciones en process().
class Meter {
public:
    Readings out;
    void prepare(double fs, int maxBlock) {
        for (int c=0;c<2;++c) {
            double K=std::tan(juce::MathConstants<double>::pi*1681.974450955533/fs), Q=0.7071752369554196;
            double Vh=std::pow(10.0,3.999843853973347/20.0), Vb=std::pow(Vh,0.4996667741545416), a0=1+K/Q+K*K;
            shelf[c]={(Vh+Vb*K/Q+K*K)/a0, 2*(K*K-Vh)/a0, (Vh-Vb*K/Q+K*K)/a0, 2*(K*K-1)/a0, (1-K/Q+K*K)/a0};
            K=std::tan(juce::MathConstants<double>::pi*38.13547087602444/fs); Q=0.5003270373238773; a0=1+K/Q+K*K;
            hp[c]={1,-2,1, 2*(K*K-1)/a0, (1-K/Q+K*K)/a0};
        }
        hop=(int)std::round(fs*0.1);
        block=juce::jmax(1,maxBlock);
        os.initProcessing((size_t)block);
        reset();
    }
    void reset() {
        for (int c=0;c<2;++c) { shelf[c].z1=shelf[c].z2=hp[c].z1=hp[c].z2=0; }
        ring.fill(0); tpRing.fill(0); count.fill(0); sum.fill(0);
        pos=n=filled=0; e=ll=rr=lr=0; hopTp=maxTp=maxPk=0; wasClip=false; os.reset();
        out.momentary=out.shortTerm=out.integrated=out.truePeak=out.peak=-100;
        out.psr=out.corr=out.balance=out.width=0; out.clips=0;
    }
    void process(const juce::AudioBuffer<float>& buf) {
        for (int start=0; start<buf.getNumSamples(); start+=block)
            chunk(buf,start,juce::jmin(block,buf.getNumSamples()-start));
    }
private:
    static float lufs(double z) { return z>1e-12 ? (float)(-0.691+10*std::log10(z)) : -100.f; }
    void chunk(const juce::AudioBuffer<float>& buf, int start, int len) {
        const int ch=juce::jmin(2,buf.getNumChannels());
        if (ch==0) return;
        const float* in[2]={buf.getReadPointer(0,start), buf.getReadPointer(ch-1,start)};
        auto up=os.processSamplesUp(juce::dsp::AudioBlock<const float>(in,2,(size_t)len));
        for (int c=0;c<2;++c)
            for (size_t i=0;i<up.getNumSamples();++i)
                hopTp=juce::jmax(hopTp,std::abs(up.getSample(c,(int)i)));
        for (int i=0;i<len;++i) {
            const double l=in[0][i], r=in[1][i];
            const float pk=(float)juce::jmax(std::abs(l),std::abs(r));
            maxPk=juce::jmax(maxPk,pk);
            const bool clip=pk>=1.0f;
            if (clip && !wasClip) ++out.clips;
            wasClip=clip;
            for (int c=0;c<ch;++c) { double k=hp[c].run(shelf[c].run(c==0?l:r)); e+=k*k; }
            ll+=l*l; rr+=r*r; lr+=l*r;
            if (++n>=hop) endHop();
        }
        maxTp=juce::jmax(maxTp,hopTp,maxPk);
        out.peak=juce::Decibels::gainToDecibels(maxPk);
        out.truePeak=juce::Decibels::gainToDecibels(maxTp);
    }
    double mean(int blocks) const {
        double s=0; for (int i=1;i<=blocks;++i) s+=ring[(size_t)((pos-i+30)%30)];
        return s/blocks;
    }
    void endHop() {
        ring[(size_t)pos]=e/n; tpRing[(size_t)pos]=hopTp; maxTp=juce::jmax(maxTp,hopTp);
        pos=(pos+1)%30; filled=juce::jmin(30,filled+1);
        if (filled>=4) {
            const double m=mean(4); const float lm=lufs(m); out.momentary=lm;
            if (lm>=-70.f) { auto b=(size_t)juce::jlimit(0,799,(int)((lm+70.f)*10)); ++count[b]; sum[b]+=m; }
            integrate();
        }
        if (filled>=30) {
            const float s=lufs(mean(30)); out.shortTerm=s;
            float t=0; for (float v:tpRing) t=juce::jmax(t,v);
            out.psr= s>-70.f ? juce::Decibels::gainToDecibels(t)-s : 0.f;
        }
        const double den=std::sqrt(ll*rr), mid=(ll+rr+2*lr), side=(ll+rr-2*lr);
        out.corr=den>1e-12 ? (float)(lr/den) : 0.f;
        out.balance=(ll>1e-12&&rr>1e-12) ? (float)(10*std::log10(rr/ll)) : 0.f;
        out.width=(mid+side)>1e-12 ? (float)(100*side/(mid+side)) : 0.f;
        e=ll=rr=lr=0; n=0; hopTp=0;
    }
    void integrate() {
        double s=0; long c=0;
        for (size_t i=0;i<800;++i) { s+=sum[i]; c+=count[i]; }
        if (c==0) return;
        const float gate=lufs(s/c)-10.f; s=0; c=0;
        for (size_t i=0;i<800;++i) if (-70.f+0.1f*(float)i>=gate) { s+=sum[i]; c+=count[i]; }
        if (c>0) out.integrated=lufs(s/c);
    }
    juce::dsp::Oversampling<float> os{2,2,juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple,true};
    Biquad shelf[2], hp[2];
    std::array<double,30> ring{}; std::array<float,30> tpRing{};
    std::array<long,800> count{}; std::array<double,800> sum{};
    int hop=4800, block=512, pos=0, n=0, filled=0;
    double e=0,ll=0,rr=0,lr=0; float hopTp=0,maxTp=0,maxPk=0; bool wasClip=false;
};
