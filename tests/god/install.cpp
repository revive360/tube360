// Real installer and POSIX operations; only progress-triggered failures are injected.
#include "god_install.hpp"
#include "picojson.h"
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <sys/stat.h>

int main(int argc,char** argv) {
    if(argc<6)return 2;
    god_install::Options options;
    options.sourceRoot=argv[1];options.manifestSha256=argv[2];
    const std::string fault=argv[3],path=argv[4];
    for(int i=5;i<argc;++i)options.deviceRoots.emplace_back(argv[i]);
    picojson::array events;
    bool triggered=false;
    std::string launcherAtFault;
    const auto target=std::filesystem::path(options.deviceRoots.front())/"Apps/Tube360GOD";
    const auto snapshotCore=[&] {
        std::ifstream file(target/"default.xex",std::ios::binary);
        const std::string bytes{std::istreambuf_iterator<char>(file),std::istreambuf_iterator<char>()};
        constexpr char hex[]="0123456789abcdef";
        for(unsigned char c:bytes){launcherAtFault+=hex[c>>4];launcherAtFault+=hex[c&15];}
    };
    options.progress=[&](const std::string& phase,const std::string& file,size_t done,size_t total) {
        events.emplace_back(picojson::object{{"phase",picojson::value(phase)},
            {"path",picojson::value(file)},{"done",picojson::value(double(done))},
            {"total",picojson::value(double(total))}});
        if(triggered)return true;
        if(fault=="crash-publish" && phase=="publish" && file==path)
            std::_Exit(86); // Actual process death: no C++ rollback/destructors run.
        if((fault=="cancel-stage" && phase=="stage" && file==path) ||
           (fault=="cancel-publish" && phase=="publish" && file==path)) {
            triggered=true;snapshotCore();return false;
        }
        if(fault=="copy-denied" && phase=="stage" && file==path) {
            triggered=true;
            if(::chmod((std::filesystem::path(options.sourceRoot)/"payload"/file).c_str(),0))return false;
        }
        if((fault=="publish-directory" && phase=="publish" && file==path) ||
           (fault=="stamp-directory" && phase=="publish")) {
            triggered=true;snapshotCore();
            const auto obstruction=target/(fault=="stamp-directory" ? ".tube360-god-installed.json" : file);
            std::filesystem::create_directories(obstruction);
            FILE* f=std::fopen((obstruction/"user-sentinel").c_str(),"wb");
            if(!f)return false;
            std::fputs("user data introduced at publish boundary",f);std::fclose(f);
        }
        return true;
    };
    const auto result=god_install::install(options);
    if(fault=="copy-denied" && triggered)
        ::chmod((std::filesystem::path(options.sourceRoot)/"payload"/path).c_str(),0444);
    picojson::object output{{"ok",picojson::value(result.ok)},
        {"reused",picojson::value(result.reused)},
        {"directory",picojson::value(result.directory)},
        {"executable",picojson::value(result.executable)},
        {"error",picojson::value(result.error)},
        {"fault_triggered",picojson::value(triggered)},
        {"launcher_at_fault_hex",picojson::value(launcherAtFault)},
        {"events",picojson::value(events)}};
    std::puts(picojson::value(output).serialize().c_str());
}
