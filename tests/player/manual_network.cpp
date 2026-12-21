// Qualidade manual x rede: timeout no /player mostra o aviso de conexão (nunca o de qualidade); Short sem a qualidade manual cai na mais próxima.
#include <cstdio>
#include <cstdlib>
#include <iostream>
#define LOG(...) SDL_Log(__VA_ARGS__)
#include "player.hpp"
#include "i18n.hpp"

static void check(bool ok, const char* message) {
    if (!ok) { std::cerr << "FAIL " << message << '\n'; std::exit(1); }
}
static bool timeout = true;
static int players = 0;
static std::string format(int h, int tag) {
    return "{\"itag\":" + std::to_string(tag) + ",\"height\":" + std::to_string(h) + ",\"width\":" + std::to_string(h * 9 / 16) + ",\"fps\":30,\"bitrate\":1000000,"
           "\"mimeType\":\"video/mp4; codecs=\\\"avc1.64001f\\\"\",\"url\":\"https://fixture.googlevideo.com/video?h=" + std::to_string(h) + "\"}";
}
struct Http final : yt::Transport {
    const std::atomic_bool* stopped;
    explicit Http(const std::atomic_bool* flag = nullptr) : stopped(flag) {}
    bool cancelled() const override { return stopped && *stopped; }
    void cancel() override {}
    yt::Response request(const std::string& url, const std::string& body, bool form) override {
        yt::Request r; r.url = url; r.body = body; r.form = form; return send(r);
    }
    yt::Response send(const yt::Request& r) override {
        if (timeout) { if (r.url.find("/player?") != std::string::npos) ++players; return {0, {}, "Timeout was reached"}; }
        if (r.url.find("/player?") != std::string::npos) {
            ++players;
            if (timeout) return {0, {}, "Timeout was reached"};
            return {200, std::string(R"({"playabilityStatus":{"status":"OK"},"videoDetails":{"videoId":"short000001","lengthSeconds":"30"},"streamingData":{"expiresInSeconds":"3600","adaptiveFormats":[)")
                + format(480, 135) + "," + format(144, 160) + R"(,{"itag":140,"bitrate":128000,"mimeType":"audio/mp4; codecs=\"mp4a.40.2\"","url":"https://fixture.googlevideo.com/audio?x=1"}]}})"};
        }
        if (r.url.find("/watch?") != std::string::npos) return {200, "\"VISITOR_DATA\":\"abcdefghijklmnopqrstuvwxyz0123456789ABCD\" \"jsUrl\":\"/s/player/fixture/base.js\""};
        if (r.url.find("/s/player/") != std::string::npos) return {200, "var c={signatureTimestamp:20779};"};
        return {404};
    }
};
namespace yt {
std::unique_ptr<Transport> https(const std::atomic_bool* stop) { return std::make_unique<Http>(stop); }
}
static std::unique_ptr<player::Player> make(bool shortForm, int mode) {
    auto p = std::make_unique<player::Player>();
    p->videoMode = mode; p->shortForm = shortForm;
    p->mu = SDL_CreateMutex(); p->cv = SDL_CreateCondition(); p->nmu = SDL_CreateMutex();
    p->id = "short000001"; p->state = player::BUFFERING; p->output = player::Player::LOCAL; p->openedMs = SDL_GetTicks();
    return p;
}
int main() {
    for (bool shortForm : {false, true}) {
        timeout = true; players = 0;
        auto p = make(shortForm, playback::FIXED720);
        p->decodeOriginal();
        check(p->error != "manual_quality_failed" && p->error != "manual_quality_unavailable", "network timeout never reports a quality problem");
        check(p->consoleFailure && p->failureKind == player::Player::FAIL_OFFLINE, "network timeout is classified offline (connection notice, retry offered)");
        check(i18n::playerError(p->failureCode()) == i18n::Key::NetworkFailed && i18n::playerRetryable(p->failureCode()), "offline maps to the connection notice and can be retried");
        std::cout << "PASS timeout shortForm=" << shortForm << " players=" << players << " code=" << p->failureCode() << '\n';
    }
    timeout = false;
    auto p = make(true, playback::FIXED720);
    p->decodeOriginal();
    check(p->error != "manual_quality_unavailable" && p->media.status == "OK", "Short without the chosen manual quality has no quality notice");
    check(p->videoMode == playback::FIXED480 && p->media.video.height == 480, "Short falls to the nearest manual quality (480p over 144p)");
    auto q = make(false, playback::FIXED720);
    q->decodeOriginal();
    check(q->error == "manual_quality_unavailable" && q->videoMode == playback::FIXED720, "regular video keeps the manual quality notice when the quality really is missing");
    std::cout << "PASS manual network and short nearest\n";
}
