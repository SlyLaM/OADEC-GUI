#pragma once
#include <string>
#include <vector>
namespace oa {
using Args = std::vector<std::string>;
enum class Mode { Adm, Damf, Render, Channels };
struct Options {
    Mode mode = Mode::Adm;
    std::string layout = "7.1.4";
    std::string sample = "s24";
    std::string presentation = "2";
    std::string container = "wav";
    bool mono = false;
    bool bwf = true;
    bool reconstructBed = false;
    std::string fps = "24";
};
bool supportedCodec(const std::string& codec);
std::string muxerFor(const std::string& codec);
std::string suffixFor(const std::string& codec);
Args probe(const std::string& input);
Args demux(const std::string& input, int stream, const std::string& codec, const std::string& output);
Args info(const std::string& input);
Args decode(const std::string& input, const std::string& target, const std::string& report,
            const std::string& lossReport, const std::string& codec, const Options& options);
}
