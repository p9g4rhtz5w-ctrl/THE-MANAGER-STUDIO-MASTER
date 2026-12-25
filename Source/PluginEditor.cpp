#include "PluginEditor.h"
using juce::Colour; using juce::String; using R=juce::Rectangle<float>;
static const Colour bg(0xff171a2b), card(0xff222741), ink(0xffe8e6f5), dim(0xff8d91b5),
                    amber(0xffffb547), sky(0xff6ec6ff), pink(0xffff6fae);
static String u(const char* s) { return String::fromUTF8(s); }

View::View(Processor& p) : proc(p) {
    for (auto* c : std::initializer_list<juce::Component*>{&list,&prev,&next,&save,&saveAs,&del,&restore,&reset,&ms})
        addAndMakeVisible(c);
    history.fill(-60); specA.fill(-90); specB.fill(-90);
    refreshList();
    list.setTextWhenNothingSelected("Elegir preset");
    list.onChange=[this] {
        const int id=list.getSelectedId();
        if (id>0 && id<1000) proc.applyFactory(id-1);
        else if (id>=1000)
            if (auto xml=juce::parseXML(user[id-1000]))
                if (xml->hasTagName(proc.params.state.getType()))
                    proc.params.replaceState(juce::ValueTree::fromXml(*xml));
    };
    auto step=[this](int d) {
        const int n=list.getNumItems();
        list.setSelectedItemIndex((juce::jmax(0,list.getSelectedItemIndex())+d+n)%n);
    };
    prev.onClick=[step]{ step(-1); }; next.onClick=[step]{ step(1); };
    save.onClick=[this] { const int id=list.getSelectedId(); if (id>=1000) write(user[id-1000]); else choose(true); };
    saveAs.onClick=[this]{ choose(true); };
    del.onClick=[this] {
        const int id=list.getSelectedId();
        if (id>=1000) { user[id-1000].moveToTrash(); refreshList(); }
    };
    restore.onClick=[this] { auto f=list.onChange; if (list.getSelectedId()>0) f(); };
    reset.onClick=[this] { proc.resetRequest=true; history.fill(-60); };
    ms.onClick=[this] { ms.setButtonText(ms.getButtonText()=="L/R" ? "M/S" : "L/R"); };
    startTimerHz(30);
}
juce::File View::folder() {
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("The Manager Factory Studios/Studio Master/Presets");
}
void View::refreshList() {
    list.clear(juce::dontSendNotification);
    int i=1;
    for (auto& f:factory) list.addItem(u(f.name),i++);
    user=folder().findChildFiles(juce::File::findFiles,false,"*.xml");
    for (int k=0;k<user.size();++k) list.addItem("Usuario / "+user[k].getFileNameWithoutExtension(),1000+k);
}
void View::write(const juce::File& f) {
    if (auto xml=proc.params.copyState().createXml()) xml->writeTo(f);
    refreshList();
    list.setSelectedId(1000+user.indexOf(f),juce::dontSendNotification);
}
void View::choose(bool) {
    folder().createDirectory();
    chooser=std::make_unique<juce::FileChooser>("Guardar preset",folder(),"*.xml");
    chooser->launchAsync(juce::FileBrowserComponent::saveMode|juce::FileBrowserComponent::warnAboutOverwriting,
        [safe=juce::Component::SafePointer<View>(this)](const juce::FileChooser& c) {
            auto f=c.getResult();
            if (safe!=nullptr && f!=juce::File()) safe->write(folder().getChildFile(f.getFileNameWithoutExtension()+".xml"));
        });
}
void View::timerCallback() {
    auto r=proc.fifo.read(proc.fifo.getNumReady());
    r.forEach([this](int k) { a[(size_t)write_]=proc.left[k]; b[(size_t)write_]=proc.right[k]; write_=(write_+1)%N; });
    const bool midSide=ms.getButtonText()=="M/S";
    for (int i=0;i<N;++i) {
        const float l=a[(size_t)((write_+i)%N)], rr=b[(size_t)((write_+i)%N)];
        fa[(size_t)i]=midSide ? 0.5f*(l+rr) : l; fb[(size_t)i]=midSide ? 0.5f*(l-rr) : rr;
    }
    window.multiplyWithWindowingTable(fa.data(),N); window.multiplyWithWindowingTable(fb.data(),N);
    fft.performFrequencyOnlyForwardTransform(fa.data()); fft.performFrequencyOnlyForwardTransform(fb.data());
    const float edges[]={20,120,2000,7500,20000};
    double energy[4]{}, total=0;
    for (int i=1;i<N/2;++i) {
        const float da=juce::Decibels::gainToDecibels(fa[(size_t)i]*4/N,-90.f), db=juce::Decibels::gainToDecibels(fb[(size_t)i]*4/N,-90.f);
        specA[(size_t)i]=juce::jmax(da,specA[(size_t)i]-1.5f); specB[(size_t)i]=juce::jmax(db,specB[(size_t)i]-1.5f);
        const float hz=(float)(i*proc.rate.load()/N);
        const double pw=(double)fa[(size_t)i]*fa[(size_t)i]+(double)fb[(size_t)i]*fb[(size_t)i];
        for (int k=0;k<4;++k) if (hz>=edges[k]&&hz<edges[k+1]) { energy[k]+=pw; total+=pw; }
    }
    if (total>1e-6)
        for (int k=0;k<4;++k) bands[(size_t)k]+=0.1f*((float)(10*std::log10(energy[k]/total+1e-9))-bands[(size_t)k]);
    std::rotate(history.begin(),history.begin()+1,history.end());
    history.back()=proc.meter.out.shortTerm;
    repaint();
}
void View::resized() {
    int x=16;
    auto put=[&x](juce::Component& c,int w) { c.setBounds(x,56,w,28); x+=w+8; };
    put(prev,32); put(list,300); put(next,32); put(save,86); put(saveAs,120); put(del,86); put(restore,90); put(reset,90);
    ms.setBounds(1012,108,56,24);
}
void View::paint(juce::Graphics& g) {
    auto& m=proc.meter.out;
    g.fillAll(bg);
    auto text=[&g](const String& s,float x,float y,float w,float size,Colour c) {
        g.setColour(c); g.setFont(juce::FontOptions(size));
        g.drawText(s,R(x,y,w,size+6),juce::Justification::centredLeft);
    };
    auto panel=[&](R r,const char* title) { g.setColour(card); g.fillRoundedRectangle(r,14); text(u(title),r.getX()+14,r.getY()+10,300,15,ink); };
    auto num=[](float v) { return v<=-99 ? u("--") : String(v,1); };
    text("THE MANAGER STUDIO MASTER",16,14,600,26,amber);
    text(u("THE MANAGER FACTORY STUDIOS, DJ NELSON \"EL NIÑO\""),680,20,410,13,dim);

    panel({16,96,1068,250},"Espectro");
    const R s(30,138,1040,190);
    auto curve=[&](const std::array<float,N/2>& d,Colour c) {
        juce::Path p;
        for (int px=0;px<=520;++px) {
            const float hz=20.f*std::pow(1000.f,px/520.f);
            const int bin=juce::jlimit(1,N/2-1,(int)(hz*N/proc.rate.load()));
            const float y=juce::jmap(juce::jlimit(-90.f,0.f,d[(size_t)bin]),-90.f,0.f,s.getBottom(),s.getY());
            if (px==0) p.startNewSubPath(s.getX(),y); else p.lineTo(s.getX()+px*2.f,y);
        }
        g.setColour(c); g.strokePath(p,juce::PathStrokeType(1.8f));
    };
    for (float hz : {20.f,120.f,2000.f,7500.f}) {
        const float x=s.getX()+s.getWidth()*std::log10(hz/20)/3;
        g.setColour(dim.withAlpha(0.25f)); g.drawVerticalLine((int)x,s.getY(),s.getBottom());
        text(String((int)hz)+" Hz",x+4,s.getBottom()-16,80,11,dim);
    }
    curve(specB,sky.withAlpha(0.7f)); curve(specA,amber);

    panel({16,358,430,270},"Sonoridad (LUFS)");
    const float target=proc.value(0), tol=proc.value(1), i=m.integrated;
    const Colour state= i<=-99 ? dim : i<target-tol ? sky : i>target+tol ? pink : amber;
    text(num(i),30,388,180,54,state);
    text(u(i<=-99 ? "Sin señal" : i<target-tol ? "Bajo" : i>target+tol ? "Alto" : "Correcto"),30,450,150,16,state);
    text("Corto plazo  "+num(m.shortTerm),220,390,220,16,ink);
    text(u("Momentáneo  ")+num(m.momentary),220,414,220,16,ink);
    text("PSR  "+String(m.psr.load(),1)+" dB",220,438,220,16,ink);
    text("Meta  "+String(target,1),220,462,220,16,dim);
    const R h(30,500,402,112);
    auto ly=[&](float v) { return juce::jmap(juce::jlimit(-36.f,-4.f,v),-36.f,-4.f,h.getBottom(),h.getY()); };
    g.setColour(amber.withAlpha(0.18f)); g.fillRect(h.getX(),ly(target+tol),h.getWidth(),ly(target-tol)-ly(target+tol));
    juce::Path hp;
    for (size_t k=0;k<history.size();++k) {
        const float x=h.getX()+h.getWidth()*(float)k/299.f;
        if (k==0) hp.startNewSubPath(x,ly(history[k])); else hp.lineTo(x,ly(history[k]));
    }
    g.setColour(ink); g.strokePath(hp,juce::PathStrokeType(1.5f));

    panel({458,358,290,270},"Imagen estéreo");
    const juce::Point<float> c(603,470);
    g.setColour(sky.withAlpha(0.6f));
    for (int k=0;k<1024;++k) {
        const size_t j=(size_t)((write_-1024+k+N)%N);
        g.fillRect(c.x+(b[j]-a[j])*50.f, c.y-juce::jlimit(-1.4f,1.4f,a[j]+b[j])*50.f,1.5f,1.5f);
    }
    text(u("Correlación  ")+String(m.corr.load(),2),472,548,260,15,m.corr<0?pink:ink);
    text("Anchura  "+String(m.width.load(),0)+" %",472,572,260,15,ink);
    text("Balance R-L  "+String(m.balance.load(),1)+" dB",472,596,260,15,ink);

    panel({760,358,324,270},"Balance tonal vs. referencia");
    const char* names[]={"Graves","Medios","M. altos","Brillo"};
    for (int k=0;k<4;++k) {
        const float y=402+k*55.f, d=bands[(size_t)k]-proc.value(3+k), mid=922;
        text(names[k],774,y,90,14,ink); text(String(d,1)+" dB",1010,y,70,14,ink);
        const float w=juce::jlimit(-12.f,12.f,d)*11.f;
        g.setColour(std::abs(d)>3?pink:amber); g.fillRoundedRectangle(juce::jmin(mid,mid+w),y+24,std::abs(w),10,3);
        g.setColour(ink); g.fillRect(mid,y+20,2.f,18.f);
    }

    const float tp=m.truePeak, limit=proc.value(2);
    text("Pico  "+num(m.peak)+" dBFS",16,644,200,18,ink);
    text("True Peak  "+num(tp)+" dBTP",230,644,260,18,tp>limit?pink:ink);
    text(u("Límite  ")+String(limit,1),500,644,150,18,dim);
    text("Clips  "+String(m.clips.load()),660,644,120,18,m.clips>0?pink:ink);
    if (tp>limit) text("Aviso: True Peak sobre el límite",800,644,290,16,pink);
}
Editor::Editor(Processor& p) : AudioProcessorEditor(p), view(p) {
    addAndMakeVisible(view);
    view.setBounds(0,0,1100,680);
    setResizable(true,true);
    getConstrainer()->setFixedAspectRatio(1100.0/680.0);
    setResizeLimits(825,510,2200,1360);
    setSize(1100,680);
}
void Editor::resized() { view.setTransform(juce::AffineTransform::scale(getWidth()/1100.f)); }
