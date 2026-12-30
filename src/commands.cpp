#include "commands.h"
#include <stdexcept>
#include <algorithm>
namespace oa {
bool supportedCodec(const std::string& c) {
    return c=="truehd" || c=="mlp" || c=="eac3" || c=="ac3";
}
std::string muxerFor(const std::string& c) {
    if(!supportedCodec(c)) throw std::invalid_argument("Unsupported audio codec");
    return c;
}
std::string suffixFor(const std::string& c) {
    muxerFor(c);
    return c=="truehd" ? ".thd" : c=="eac3" ? ".ec3" : "."+c;
}
Args probe(const std::string& input) {
    return {"-v","error","-show_streams","-show_format","-of","json","-i",input};
}
Args demux(const std::string& input, int stream, const std::string& codec, const std::string& output) {
    if(stream<0) throw std::invalid_argument("Stream index is required");
    return {"-nostdin","-hide_banner","-loglevel","warning","-n","-progress","pipe:1",
        "-i",input,"-map","0:"+std::to_string(stream),"-c:a","copy","-vn","-sn","-dn",
        "-f",muxerFor(codec),output};
}
Args info(const std::string& input) {return {"info",input};}
Args decode(const std::string& input,const std::string& target,const std::string& report,
            const std::string& loss,const std::string& codec,const Options& o) {
    if(!supportedCodec(codec)) throw std::invalid_argument("Unsupported audio codec");
    const bool objects = o.mode==Mode::Adm || o.mode==Mode::Damf || o.mode==Mode::Render;
    if(objects && codec!="truehd" && codec!="eac3") throw std::invalid_argument("Object export requires TrueHD Atmos or E-AC-3 JOC");
    Args a={"decode",input,"--events","-","--report",report};
    if(o.mode==Mode::Adm || o.mode==Mode::Damf) {
        a.insert(a.end(),{"--format",o.mode==Mode::Adm?"adm":"damf","--loss-report",loss});
        if(o.mode==Mode::Damf) a.insert(a.end(),{"--fps",o.fps});
        if(o.reconstructBed && codec=="truehd") a.push_back("--reconstruct-bed");
    } else {
        if(o.mode==Mode::Render) a.insert(a.end(),{"--render",o.layout});
        else if(codec=="truehd" || codec=="mlp") a.insert(a.end(),{"-p",o.presentation});
        a.insert(a.end(),{"--format",o.container,"--sample-format",o.sample});
        if(o.mono) a.push_back("--split-mono");
        if(o.bwf && o.container=="wav") a.push_back("--bext");
    }
    a.insert(a.end(),{"-o",target});
    return a;
}
}
