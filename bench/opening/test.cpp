#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <cstring>
#define LOG(...) SDL_Log(__VA_ARGS__)
#include "player.hpp"
#include "yt/media.hpp"
#include "parallel_open.hpp"
#include <chrono>
#include <map>
#include <mutex>
#include <thread>
#include "h264.hpp"
#include <fstream>
#include <iostream>

static void check(bool value,const char* message) {
    if(!value){std::cerr<<"FAIL "<<message<<'\n';std::exit(1);}
}
// O-player: a fixture de áudio, as latências e os relógios dos pedidos de cada URL.
static std::string audioFixture;
static std::atomic<unsigned> fixtureDelayMs{0};
static std::mutex fixtureMu;
struct Seen { uint64_t first=0, firstEnd=0; unsigned requests=0; std::vector<std::pair<long long,long long>> ranges; };
static std::map<std::string,Seen> fixtureSeen;
static uint64_t nowMs() { return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
struct FileTransport final : yt::Transport {
    std::string path;
    const std::atomic_bool* stop=nullptr;
    std::atomic_bool aborted{false};
    bool cancelled() const override { return aborted || (stop && *stop); }
    void cancel() override { aborted=true; }
    explicit FileTransport(std::string p) : path(std::move(p)) {}
    yt::Response request(const yt::string&,const yt::string&,bool) override { return {0,"","unexpected request"}; }
    yt::Response send(const yt::Request& request) override {
        if(cancelled())return {0,"","cancelled"};
        long long wanted=0,wantedEnd=0;
        std::sscanf(request.headers.empty() ? "" : request.headers[0].c_str(),"Range: bytes=%lld-%lld",&wanted,&wantedEnd);
        uint64_t began=nowMs();
        {std::lock_guard<std::mutex> lock(fixtureMu);auto& seen=fixtureSeen[request.url];
         if(!seen.requests++)seen.first=began;seen.ranges.push_back({wanted,wantedEnd});}
        auto finish=[&](yt::Response r) {
            std::lock_guard<std::mutex> lock(fixtureMu);auto& seen=fixtureSeen[request.url];
            if(!seen.firstEnd)seen.firstEnd=nowMs();return r;
        };
        for(unsigned waited=0;waited<fixtureDelayMs && !cancelled();waited+=5)std::this_thread::sleep_for(std::chrono::milliseconds(5));
        if(request.url.ends_with("/audio-hang")) {
            while(!cancelled())std::this_thread::sleep_for(std::chrono::milliseconds(2));
            return {0,"","cancelled"};
        }
        if(cancelled())return {0,"","cancelled"};
        if(request.url.ends_with("/broken") || request.url.ends_with("/audio-broken"))
            return finish({206,std::string(64,'\0'),"","bytes 0-63/64"});
        const std::string& source=request.url.ends_with("/audio") ? audioFixture : path;
        std::ifstream file(source,std::ios::binary);check(bool(file),"fixture exists");
        file.seekg(0,std::ios::end);auto length=int64_t(file.tellg());
        long long begin=0,end=0;
        check(request.headers.size()==1 && std::sscanf(request.headers[0].c_str(),"Range: bytes=%lld-%lld",&begin,&end)==2,"bounded Range request");
        if(begin>=length)return {416};
        end=std::min(end,(long long)length-1);file.seekg(begin);
        std::string bytes(size_t(end-begin+1),'\0');file.read(bytes.data(),bytes.size());
        check(size_t(file.gcount())==bytes.size(),"sparse fixture read complete");
        return finish({206,std::move(bytes),"","bytes "+std::to_string(begin)+"-"+std::to_string(end)+"/"+std::to_string(length)});
    }
};
static std::string playerFixture;
namespace yt {
std::unique_ptr<Transport> https(const std::atomic_bool* stop) {
    auto result=std::make_unique<FileTransport>(playerFixture);result->stop=stop;return result;
}
}
static void fallbackDoesNotPunishNextVideo() {
    player::Player p;
    p.mu=SDL_CreateMutex();p.cv=SDL_CreateCondition();p.nmu=SDL_CreateMutex();
    auto play=[&](const char* id,bool broken) {
        p.halt();
        p.media={};p.media.id=id;p.media.status="OK";p.media.duration=10800;p.media.ttl=3600;
        p.media.video={broken?"https://fixture.googlevideo.com/broken":"https://fixture.googlevideo.com/video",137,1080,25};
        if(broken)p.media.lowerVideo.push_back({"https://fixture.googlevideo.com/video",136,720,25});
        p.media.videoLadder={p.media.video};
        p.media.videoLadder.insert(p.media.videoLadder.end(),p.media.lowerVideo.begin(),p.media.lowerVideo.end());
        p.cachedQuality=720;p.cachedVideoMode=playback::DETAIL;p.cachedAudio="original";p.validUntil=SDL_GetTicks()+60000;
        p.start(id,120,"fixture",10800,720,false,false,playback::DETAIL);
        uint64_t deadline=SDL_GetTicks()+5000;
        while(SDL_GetTicks()<deadline && p.state!=player::PLAYING && p.state!=player::FAILED) {
            if(auto* frame=p.take())p.recycle(frame);
            SDL_Delay(2);
        }
        check(p.state==player::PLAYING && p.position()>=120 && p.position()<121,"actual player opens fallback at correct initial seek");
    };
    play("first000001",true);
    check(p.activeVideoItag==136 && p.adapted,"malformed header actually exercises lower source");
    check(p.videoMode==playback::DETAIL && p.quality==720 && p.qualityRecovery.failed.empty(),"opening failure does not become a measured performance penalty");
    play("second00002",false);
    check(p.activeVideoItag==137 && !p.adapted && p.qualityRecovery.failed.empty(),"next video retains original profile and first source");
    p.halt();SDL_DestroyCondition(p.cv);SDL_DestroyMutex(p.mu);SDL_DestroyMutex(p.nmu);
    std::cout<<"PASS opening failure -> lower source; next video -> original source, no performance penalty\n";
}
// O-player: cabeçalho do áudio em paralelo ao do vídeo.
static void parallelOpenUnit() {
    using namespace std::chrono;
    auto began=steady_clock::now();
    auto since=[&]{return int(duration_cast<milliseconds>(steady_clock::now()-began).count());};
    { // dois lados de 300 ms: o total é um lado só
        player::ParallelOpen open;
        check(open.start([]{std::this_thread::sleep_for(milliseconds(300));return 7;},[]{}),"worker thread");
        std::this_thread::sleep_for(milliseconds(300));
        check(open.join()==7 && since()<500,"both sides overlap");
    }
    { // falha de um dos lados chega ao chamador sem travar
        player::ParallelOpen open;open.start([]{return AVERROR_INVALIDDATA;},[]{});
        check(open.join()==AVERROR_INVALIDDATA,"partial failure is reported");
    }
    { // abort interrompe uma abertura pendurada e espera o thread
        std::atomic_bool stop{false};player::ParallelOpen open;
        open.start([&]{while(!stop)std::this_thread::sleep_for(milliseconds(1));return AVERROR_EXIT;},[&]{stop=true;});
        began=steady_clock::now();open.abort();
        check(since()<200 && !open.started(),"abort cancels a hung open");
    }
    { // o destrutor também aborta (retorno antecipado do player)
        std::atomic_bool stop{false};began=steady_clock::now();
        {player::ParallelOpen open;open.start([&]{while(!stop)std::this_thread::sleep_for(milliseconds(1));return 0;},[&]{stop=true;});}
        check(since()<200,"destructor aborts the open");
    }
    std::cout<<"PASS ParallelOpen: overlap, partial failure, abort, destructor\n";
}
static void firstRangeIsSmallForAudioOnly() {
    for(bool small:{true,false}) {
        {std::lock_guard<std::mutex> lock(fixtureMu);fixtureSeen.clear();}
        yt::RangeFile file(std::make_unique<FileTransport>(audioFixture),"https://fixture.googlevideo.com/audio",nullptr);
        if(small)file.firstChunk=128*1024;
        file.aheadEnabled=false;h264::Stream stream;
        check(stream.open(&file,yt::RangeFile::pull,1,true,false,yt::RangeFile::seek)>=0,"open AAC fixture");
        std::lock_guard<std::mutex> lock(fixtureMu);auto& seen=fixtureSeen["https://fixture.googlevideo.com/audio"];
        check(!seen.ranges.empty() && seen.ranges[0].first==0,"first range starts at 0");
        check(seen.ranges[0].second==(small ? 128*1024-1 : yt::RangeFile::chunk-1),"first range size");
        std::cout<<"PASS first range "<<(small?"audio":"default")<<" bytes=0-"<<seen.ranges[0].second<<" requests="<<seen.requests<<"\n";
    }
}
struct Opened { bool playing, failed; uint64_t ms; };
static Opened openWithAudio(player::Player& p,const char* id,const char* video,const char* audio,bool lower=false,unsigned timeoutMs=6000) {
    p.halt();
    p.media={};p.media.id=id;p.media.status="OK";p.media.duration=10800;p.media.ttl=3600;
    p.media.video={video,137,1080,25};
    if(lower)p.media.lowerVideo.push_back({"https://fixture.googlevideo.com/video",136,720,25});
    p.media.audio={audio,140,0,0};
    p.media.videoLadder={p.media.video};
    p.media.videoLadder.insert(p.media.videoLadder.end(),p.media.lowerVideo.begin(),p.media.lowerVideo.end());
    p.cachedQuality=720;p.cachedVideoMode=playback::DETAIL;p.cachedAudio="original";p.validUntil=SDL_GetTicks()+60000;
    {std::lock_guard<std::mutex> lock(fixtureMu);fixtureSeen.clear();}
    uint64_t began=SDL_GetTicks();
    p.start(id,0,"fixture",10800,720,false,false,playback::DETAIL);
    while(SDL_GetTicks()-began<timeoutMs && p.state!=player::PLAYING && p.state!=player::FAILED) {
        if(auto* frame=p.take())p.recycle(frame);
        SDL_Delay(2);
    }
    return {p.state==player::PLAYING,p.state==player::FAILED,SDL_GetTicks()-began};
}
static void audioOpensInParallelWithVideo() {
    setenv("SDL_AUDIODRIVER","dummy",1);check(SDL_InitSubSystem(SDL_INIT_AUDIO),"dummy audio");
    player::Player p;
    p.mu=SDL_CreateMutex();p.cv=SDL_CreateCondition();p.nmu=SDL_CreateMutex();
    SDL_AudioSpec spec{SDL_AUDIO_F32,2,44100};
    p.audio=SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,&spec,nullptr,nullptr);check(p.audio,"audio stream");
    const std::string video="https://fixture.googlevideo.com/video",audio="https://fixture.googlevideo.com/audio";
    { // sucesso: o 1º pedido do áudio sai antes de o 1º pedido do vídeo voltar, e os dois tocam
        fixtureDelayMs=300;
        auto r=openWithAudio(p,"parallel0001",video.c_str(),audio.c_str());
        fixtureDelayMs=0;
        check(r.playing && p.hasAudio,"video and audio open and play");
        std::lock_guard<std::mutex> lock(fixtureMu);
        auto& v=fixtureSeen[video];auto& a=fixtureSeen[audio];
        check(v.first && a.first && v.firstEnd,"both headers requested");
        std::cout<<"audio first request at +"<<(long long)(a.first-v.first)<<" ms of the video's; video first request took "
                 <<(long long)(v.firstEnd-v.first)<<" ms; audio ranges "<<a.ranges[0].first<<"-"<<a.ranges[0].second<<"\n";
        check(a.first<v.firstEnd,"audio header starts before the video's first range returns");
        check(a.ranges[0].second==128*1024-1,"audio first range is 128 KiB");
        std::cout<<"PASS audio header overlaps video header; both tracks play\n";
    }
    { // o áudio falha, o vídeo abre: erro como antes (sem travar), os dois lados encerrados
        auto r=openWithAudio(p,"audiobroken1",video.c_str(),"https://fixture.googlevideo.com/audio-broken");
        check(r.failed && !r.playing && r.ms<3000,"audio failure fails the open once");
        std::cout<<"PASS audio failure -> FAILED in "<<r.ms<<" ms\n";
    }
    { // o vídeo falha de vez com o áudio pendurado: o áudio é abortado, não esperado
        auto r=openWithAudio(p,"videobroken1","https://fixture.googlevideo.com/broken","https://fixture.googlevideo.com/audio-hang");
        check(r.failed && !r.playing && r.ms<3000,"video failure aborts the pending audio open");
        std::cout<<"PASS video failure with hung audio -> FAILED in "<<r.ms<<" ms (audio aborted)\n";
    }
    { // o usuário sai durante a abertura: halt() volta rápido com os dois pendurados
        fixtureDelayMs=5000;
        p.halt();p.media={};p.media.id="userleaves1";p.media.status="OK";p.media.duration=10800;p.media.ttl=3600;
        p.media.video={video,137,1080,25};p.media.audio={"https://fixture.googlevideo.com/audio-hang",140,0,0};
        p.media.videoLadder={p.media.video};
        p.cachedQuality=720;p.cachedVideoMode=playback::DETAIL;p.cachedAudio="original";p.validUntil=SDL_GetTicks()+60000;
        p.start("userleaves1",0,"fixture",10800,720,false,false,playback::DETAIL);
        SDL_Delay(150);uint64_t began=SDL_GetTicks();p.halt();uint64_t took=SDL_GetTicks()-began;
        fixtureDelayMs=0;
        check(took<1500,"leaving during the open does not wait for either header");
        std::cout<<"PASS leaving during open: halt() took "<<took<<" ms\n";
    }
    p.halt();SDL_DestroyAudioStream(p.audio);p.audio=nullptr;
    SDL_DestroyCondition(p.cv);SDL_DestroyMutex(p.mu);SDL_DestroyMutex(p.nmu);
}
int main(int argc,char** argv) {
    check(argc==2,"generated fixture directory required");SDL_Init(0);
    for(const char* name : {"long25","hdr60"}) {
        std::string path=std::string(argv[1])+"/"+name+"/source.mp4";
        yt::RangeFile file(std::make_unique<FileTransport>(path),"https://fixture.googlevideo.com/video",nullptr);
        file.aheadEnabled=false;h264::Stream stream;
        int r=stream.open(&file,yt::RangeFile::pull,1,false,true,yt::RangeFile::seek);
        check(r>=0,"open three-hour MP4");
        check(file.length>INT64_C(2147483648) && avio_size(stream.io)==file.length,"64-bit AVIO size is exact above 2 GiB");
        check(file.requests<=2 && file.bytes<=2*yt::RangeFile::chunk,"header does not scan media fragments");
        auto* track=stream.fmt->streams[stream.vi];
        check(std::abs(track->duration*av_q2d(track->time_base)-10800)<.01,"full sidx duration");
        for(double seconds : {120.0,10000.0}) {
            check(stream.seekTime(seconds)>=0,"initial and >2 GiB seek");
            check(av_read_frame(stream.fmt,stream.pkt)>=0,"packet after seek");
            double pts=stream.pkt->pts*av_q2d(track->time_base);
            check(std::abs(pts-seconds)<.01,"seek selects correct fragment timestamp");
            avcodec_flush_buffers(stream.video);
            check(avcodec_send_packet(stream.video,stream.pkt)>=0,"submit real AVC packet");
            av_packet_unref(stream.pkt);
            bool decoded=false;
            for(int i=0;i<20 && !decoded;++i) {
                int result=avcodec_receive_frame(stream.video,stream.frame);
                if(result>=0){decoded=true;break;}
                check(result==AVERROR(EAGAIN),"decode after sparse seek");
                check(av_read_frame(stream.fmt,stream.pkt)>=0,"continue fragment");
                check(avcodec_send_packet(stream.video,stream.pkt)>=0,"submit next packet");av_packet_unref(stream.pkt);
            }
            check(decoded && stream.frame->width==1280 && stream.frame->height==720,"real decoded frame after seek");
            if(std::string(name)=="hdr60")check(stream.frame->color_trc==AVCOL_TRC_SMPTE2084,"PQ metadata survives 60 fps opening");
            av_frame_unref(stream.frame);
        }
        check(file.requests<=8,"bounded transfers for header and both seeks");
        std::cout<<"PASS "<<name<<" length="<<file.length<<" requests="<<file.requests<<" bytes="<<file.bytes<<" seek=120,10000 decoded=1\n";
    }
    playerFixture=std::string(argv[1])+"/long25/source.mp4";
    fallbackDoesNotPunishNextVideo();
    audioFixture=std::string(argv[1])+"/audio/source.mp4";
    parallelOpenUnit();firstRangeIsSmallForAudioOnly();audioOpensInParallelWithVideo();
}
