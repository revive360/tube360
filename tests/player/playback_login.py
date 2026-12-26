"""Run the player retry and cache guards against a fake account, offline."""
from pathlib import Path
import subprocess
import tempfile

src = Path(__file__).resolve().parents[2] / "client/src"
player = (src / "player_h264.hpp").read_text()
retry = player[player.index("  const bool loginRequired"):player.index('  if (media.status == "OK" && shortForm')]
failure = player[player.index('    if (media.reason == "members"'):player.index("    failureKind = failureKindOf(media.failure")]
cache = next(line.strip()[4:-3] for line in player.splitlines() if "media.id != id || sourceLimit" in line)
code = r'''
#include <algorithm>
#include <cassert>
#include "i18n.hpp"
#define LOG(...) ((void)0)
int SDL_GetTicks() { return 1; }
struct Media { std::string status="LOGIN_REQUIRED", reason="", id="video"; int ttl=60; };
struct Fake {
  Media media, reply;
  bool memberVideo=false, stop=false, signedIn=true, renew=true, consoleFailure=true;
  int attempts=0, requests=0, validUntil=100, state=0, FAILED=1;
  std::string error, refused, id="video", body="response";
  Fake *memberAccount=this, *youtube=this;
  bool active() { return signedIn; }
  std::string accessToken() { return signedIn ? "fixture" : ""; }
  std::string memberResponse2(std::string reason) {
    ++attempts; refused=reason; memberVideo=!body.empty(); return body;
  }
  Media player(std::string, int, void*, int, int, std::string response, int) {
    assert(response=="response"); ++requests; return reply;
  }
  void capSource() {}
  bool refresh() {
    int sourceLimit=0,cachedQuality=0,videoMode=0,cachedVideoMode=0,cachedAudio=0,
        audioSelection=0,cachedStable=0,stableOn=0;
    return ''' + cache + r''';
  }
  void run() {
    int quality=0, videoMode=0, audioSelection=0, stableOn=0;
''' + retry + '''
    if(media.status!="OK") {
''' + failure + r'''
    }
  }
};
int main() {
  Fake ok; assert(ok.refresh()); ok.reply.status="OK"; ok.run();
  assert(ok.requests==1 && ok.error.empty() && !ok.refresh());
  Fake denied; denied.run();
  assert(denied.requests==1 && denied.error=="login_required" && denied.state==denied.FAILED);
  assert(!denied.renew && !denied.consoleFailure && denied.refresh());
  assert(i18n::playerError(denied.error)==i18n::Key::PlaybackLogin);
  Fake guest; guest.signedIn=false; guest.run(); assert(!guest.attempts);
  Fake empty; empty.body.clear(); empty.run(); assert(empty.attempts==1 && !empty.requests);
  Fake prior; prior.memberVideo=true; prior.run(); assert(!prior.attempts);
  Fake stopped; stopped.stop=true; stopped.run(); assert(!stopped.attempts);
  Fake members; members.media.reason="members"; members.run();
  assert(!members.attempts && members.error=="members");
  for (auto reason : {"private","age"}) {
    Fake restricted; restricted.media.reason=reason; restricted.run();
    assert(restricted.requests==1 && restricted.error==reason);
  }
}
'''
with tempfile.TemporaryDirectory() as tmp:
    exe = Path(tmp) / "playback_login"
    subprocess.run(["c++", "-std=c++20", "-I", str(src), "-x", "c++", "-", "-o", str(exe)],
                   input=code, text=True, check=True)
    subprocess.run([exe], check=True)
    print("PASS playback sign-in retry, refusal handling and failed cache invalidation")
