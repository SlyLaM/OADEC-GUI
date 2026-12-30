#include "commands.h"
#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
using namespace oa;
void check(bool b,const char* message) {if(!b) {std::cerr<<message<<"\n";std::exit(1);}}
bool has(const Args& a,const std::string& f) {return std::find(a.begin(),a.end(),f)!=a.end();}
std::string value(const Args& a,const std::string& f) {
    auto i=std::find(a.begin(),a.end(),f); return i!=a.end() && ++i!=a.end()?*i:"";
}
int main(){
    check(supportedCodec("truehd") && !supportedCodec("aac"),"codec gate");
    check(suffixFor("eac3")==".ec3","suffix");
    const std::string input="/Volumes/Test Movie/épisode.mkv";
    auto d=demux(input,3,"eac3","/tmp/source.ec3");
    check(value(d,"-map")=="0:3" && value(d,"-c:a")=="copy","lossless selected track mapping");
    check(value(d,"-i")==input && has(d,"-n"),"unaltered Unicode path and overwrite protection");
    Options o;
    auto a=decode("x.thd","master","report.json","loss.json","truehd",o);
    check(value(a,"--format")=="adm" && has(a,"--loss-report"),"ADM export");
    check(!has(a,"--sample-format") && !has(a,"--split-mono") && !has(a,"--dolby-origin-tag"),"ADM flags");
    check(!has(a,"--reconstruct-bed"),"bed reconstruction defaults off");
    o.reconstructBed=true;
    a=decode("x.thd","master","report.json","loss.json","truehd",o);
    check(has(a,"--reconstruct-bed"),"TrueHD ADM experimental bed flag");
    a=decode("x.ec3","master","report.json","loss.json","eac3",o);
    check(!has(a,"--reconstruct-bed"),"E-AC-3 ADM remains unchanged");
    o.mode=Mode::Damf; o.fps="25";
    a=decode("x.ec3","master","report.json","loss.json","eac3",o);
    check(value(a,"--format")=="damf" && value(a,"--fps")=="25","DAMF FPS");
    check(!has(a,"--reconstruct-bed"),"E-AC-3 DAMF remains unchanged");
    a=decode("x.thd","master","report.json","loss.json","truehd",o);
    check(has(a,"--reconstruct-bed") && value(a,"--fps")=="25","TrueHD DAMF experimental bed flag");
    o.mode=Mode::Render;o.mono=true;
    a=decode("x.ec3","master.wav","report.json","loss.json","eac3",o);
    check(value(a,"--render")=="7.1.4" && value(a,"--sample-format")=="s24" && has(a,"--split-mono"),"mono render");
    a=decode("x.thd","master.wav","report.json","loss.json","truehd",o);
    check(!has(a,"--reconstruct-bed"),"PCM renders never reconstruct bed");
    o.mode=Mode::Channels; o.presentation="2";
    a=decode("x.thd","master.wav","report.json","loss.json","truehd",o);
    check(value(a,"-p")=="2" && !has(a,"--render"),"TrueHD compatibility mix");
    check(!has(a,"--reconstruct-bed"),"PCM presentations never reconstruct bed");
    a=decode("x.ec3","master.wav","report.json","loss.json","eac3",o);
    check(!has(a,"-p"),"EAC3 programme default");
    bool rejected=false;
    try {o.mode=Mode::Adm; decode("x.ac3","master","r","l","ac3",o);}catch(const std::invalid_argument&){rejected=true;}
    check(rejected,"reject AC3 object export");
    std::cout<<"All command tests passed\n";
}
