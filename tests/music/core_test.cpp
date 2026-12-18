// Core da Música (0.4.5 M), com transporte falso e respostas sintéticas (ids, títulos e canais inventados):
//  (1) /player: a escada de áudio AAC (139 baixa, 140 normal, 141 alta) chega inteira em `audioLadder` e a escolha automática continua a 140;
//  (2) a aba Podcasts da Música: browse FEmusic_non_music_audio pelo `q=podcasts` do início, com programas e episódios.
#include "yt/catalog.hpp"
#include "yt/client.hpp"
#include <cstdlib>
#include <deque>
#include <fstream>
#include <iostream>
#include <sstream>
using yt::string;
static int checks = 0;
static void check(bool ok, const string& what) { ++checks; if (!ok) { std::cerr << "FAIL " << what << '\n'; std::exit(1); } }
static string read(const string& name) { std::ifstream in(string(MUSIC_FIXTURES) + "/" + name); check(bool(in), "fixture " + name); std::stringstream s; s << in.rdbuf(); return s.str(); }

struct Http : yt::Transport {
  struct Step { string url, reply; yt::catalog::Object args; };
  std::deque<Step> steps; unsigned requests = 0;
  void add(string url, string reply, yt::catalog::Object args = {}) { steps.push_back({url, std::move(reply), std::move(args)}); }
  yt::Response request(const string& url, const string& body = {}, bool form = false) override { yt::Request q; q.url = url; q.body = body; q.form = form; return send(q); }
  yt::Response send(const yt::Request& q) override {
    ++requests;
    check(!steps.empty(), "unexpected request " + q.url);
    auto s = std::move(steps.front()); steps.pop_front();
    check(q.url == s.url, "request URL " + q.url + " wanted " + s.url);
    if (!q.body.empty()) {
      yt::catalog::J data; check(yt::catalog::parse(q.body, data), "request JSON");
      for (const auto& kv : s.args) check(yt::catalog::get(data, kv.first) == kv.second, "request field " + kv.first);
    }
    return {200, s.reply, {}};
  }
};

static string audioFormat(int itag, const char* codec, int bitrate, const char* mime = "audio/mp4") {
  return "{\"itag\":" + std::to_string(itag) + ",\"url\":\"https://rr1.googlevideo.com/videoplayback?itag=" + std::to_string(itag) + "&expire=4102444800\",\"mimeType\":\"" + mime + "; codecs=\\\"" + codec + "\\\"\",\"bitrate\":" + std::to_string(bitrate) + "}";
}
static string playerJson(const string& formats) {
  return "{\"playabilityStatus\":{\"status\":\"OK\"},\"videoDetails\":{\"videoId\":\"fixtureAud1\",\"lengthSeconds\":\"200\",\"title\":\"Faixa\",\"author\":\"Banda Ficticia\",\"channelId\":\"UCfixture0000000000000000\"},"
         "\"streamingData\":{\"expiresInSeconds\":\"21540\",\"adaptiveFormats\":[" + formats + "]}}";
}

// Página de programa de podcast (MPSPP) com `count` episódios e, se `next` não for vazio, o token da página seguinte.
static string episodePage(int from, int count, const string& next, bool continuation) {
  string items;
  for (int i = from; i < from + count; ++i) {
    char id[16]; std::snprintf(id, sizeof id, "EPS%08d", i);   // 11 caracteres
    items += string(items.empty() ? "" : ",") + "{\"musicMultiRowListItemRenderer\":{\"onTap\":{\"watchEndpoint\":{\"videoId\":\"" + id + "\"}},\"title\":{\"runs\":[{\"text\":\"Episodio " + std::to_string(i) +
             "\"}]},\"secondTitle\":{\"runs\":[{\"text\":\"Programa Longo\"}]},\"playbackProgress\":{\"musicPlaybackProgressRenderer\":{\"durationText\":{\"runs\":[{\"text\":\"" + std::to_string(30 + i % 50) + " min\"}]}}}}}";
  }
  const string tail = next.empty() ? "" : ",\"continuations\":[{\"nextContinuationData\":{\"continuation\":\"" + next + "\"}}]";
  const string shelf = "{\"contents\":[" + items + "]" + tail + "}";
  if (continuation) return "{\"continuationContents\":{\"musicShelfContinuation\":" + shelf + "}}";
  return "{\"contents\":{\"singleColumnBrowseResultsRenderer\":{\"tabs\":[{\"tabRenderer\":{\"content\":{\"sectionListRenderer\":{\"contents\":[{\"musicShelfRenderer\":" + shelf + "}]}}}}]}},\"header\":{\"musicHeaderRenderer\":{\"title\":{\"runs\":[{\"text\":\"Programa Longo\"}]}}}}";
}

int main(int argc, char** argv) {
  const string only = argc > 1 ? argv[1] : "";   // ladder | podcasts | show: roda só esse bloco (sem argumento, todos)
  if (only.empty() || only == "ladder") {  // (1) a escada de áudio
    Http h; yt::Client c(h);
    auto v = c.player("fixtureAud1", 720, nullptr, 0, "original", playerJson(audioFormat(139, "mp4a.40.5", 49000) + "," + audioFormat(140, "mp4a.40.2", 130000) + "," + audioFormat(141, "mp4a.40.2", 258000) + "," +
                      audioFormat(258, "mp4a.40.2", 386000) + "," + audioFormat(251, "opus", 140000, "audio/webm")));
    check(v.status == "OK" && h.requests == 0, "the /player body given by the caller is used as it is (no request)");
    check(v.audio.itag == 140, "Automatic keeps the normal quality (itag 140), not the highest bitrate (got " + std::to_string(v.audio.itag) + ")");
    std::vector<int> itags; for (const auto& t : v.audioLadder) itags.push_back(t.format.itag);
    check((itags == std::vector<int>{139, 140, 141, 258}), "ladder lists the direct AAC formats in the order of the answer, Opus excluded");
    check(v.audioLadder[0].format.bitrate == 49000 && v.audioLadder[2].format.bitrate == 258000, "ladder keeps each bitrate");
    bool urlsOk = true; for (const auto& t : v.audioLadder) urlsOk = urlsOk && t.format.url.find("https://rr1.googlevideo.com/") == 0;
    check(urlsOk, "ladder keeps the direct URLs");
    // sem 141 a escada não tem Alta
    auto none = c.player("fixtureAud1", 720, nullptr, 0, "original", playerJson(audioFormat(140, "mp4a.40.2", 130000)));
    check(none.audioLadder.size() == 1 && none.audioLadder[0].format.itag == 140, "a track that offers only 140 has a one-step ladder");
  }
  if (only.empty() || only == "podcasts") {  // (2) aba Podcasts
    Http h; yt::catalog::Client c(h);
    const string music = "https://music.youtube.com/", browse = "youtubei/v1/browse?prettyPrint=false";
    h.add(music, read("music-context.html"));
    h.add(music + browse, read("music-podcasts.json"), {{"browseId", yt::catalog::J(string("FEmusic_non_music_audio"))}});
    std::map<string, string> q{{"kind", "music"}, {"id", ""}, {"lang", "pt"}, {"tab", "videos"}, {"q", "podcasts"}};
    auto p = c.browse(q);
    check(p.error.empty() && !p.items.empty(), "the Podcasts tab loads (" + p.error + ")");
    const yt::catalog::Item *show = nullptr, *episode = nullptr;
    for (const auto& i : p.items) { if (i.id == "MPSPPLfixtureshow000001") show = &i; if (i.id == "EPIfix00001") episode = &i; }
    check(show && show->type == "album" && show->title == "Programa Ficticio", "a podcast show opens as a page");
    check(episode && episode->type == "video" && episode->channel == "Programa Ficticio" && episode->duration == 18780, "an episode plays as audio, with the show as author and the spoken length (5 h 13 min)");
    const yt::catalog::Item* bare = nullptr; for (const auto& i : p.items) if (i.id == "EPIfix00002") bare = &i;
    check(bare && bare->duration == -1, "an episode without playbackProgress keeps an unknown length");
    check(h.steps.empty(), "two requests in all (page context and the browse)");
    // a Home continua sendo a Home
    h.add(music + browse, read("music-home.json"), {{"browseId", yt::catalog::J(string("FEmusic_home"))}});
    std::map<string, string> home{{"kind", "music"}, {"id", ""}, {"lang", "pt"}, {"tab", "videos"}};
    check(!c.browse(home).items.empty() && h.steps.empty(), "the Music Home still asks FEmusic_home");
  }
  if (only.empty() || only == "show") {  // (3) tocar um programa de podcast com milhares de episódios: duas páginas (40 episódios), não 39 continuações
    Http h; yt::catalog::Client c(h);
    const string music = "https://music.youtube.com/", browse = "youtubei/v1/browse?prettyPrint=false";
    h.add(music, read("music-context.html"));
    h.add(music + browse, episodePage(0, 20, "tok1", false), {{"browseId", yt::catalog::J(string("MPSPPLlongshow00001"))}});
    h.add(music + browse, episodePage(20, 20, "tok2", true), {{"continuation", yt::catalog::J(string("tok1"))}});
    const unsigned before = h.requests;
    const string reply = c.handle("/api/nav/play?kind=album&id=MPSPPLlongshow00001&lang=pt");
    int rows = 0; for (char ch : reply) rows += ch == '\n';
    check(reply.rfind("ok", 0) == 0, "the podcast show queue loads: " + reply.substr(0, 80));
    check(h.requests - before <= 3, "the show queue stops after two pages, not 39 continuations (" + std::to_string(h.requests - before) + " requests)");
    check(rows >= 40, "the queue has at least 40 episodes (" + std::to_string(rows) + " rows)");
  }
  std::cout << "PASS music core: " << checks << " checks (escada de áudio 139/140/141, aba Podcasts, fila de programa)\n";
  return 0;
}
