// Cada vídeo das abas do canal sai do core com "visualizações" e "há X" separados (e a playlist com a contagem de vídeos),
// como o cartão da Home espera. Fixtures: gravações públicas do canal Google for Developers.
#include "yt/catalog.hpp"
#include <fstream>
#include <iostream>
#include <sstream>
using namespace yt::catalog;
using yt::string;
static int checks = 0;
static void check(bool ok, const string& message) { ++checks; if (!ok) { std::cerr << "FAIL " << message << '\n'; std::exit(1); } }
static string read(const string& dir, const string& name) { std::ifstream f(dir + "/" + name); std::stringstream s; s << f.rdbuf(); return s.str(); }
static Page load(const string& dir, const string& name) { J data; check(parse(read(dir, name), data), name + " parses"); return decode(data, false); }
static bool has(const string& s, const string& part) { return s.find(part) != string::npos; }

int main(int argc, char** argv) {
  if (argc != 2) return 2;
  const string dir = argv[1];
  {  // aba Vídeos: linha única "339 visualizações • há 1 hora" (sem ícone) e linha de colaboração + linha de contagem
    auto p = load(dir, "channel-videos.json");
    int videos = 0;
    for (const auto& it : p.items) if (it.type == "video") {
      ++videos;
      check(has(it.views, "visualiza"), "videos tab: views are the views (" + it.id + ": '" + it.views + "')");
      check(has(it.date, "há "), "videos tab: date is the age (" + it.id + ": '" + it.date + "')");
      check(!has(it.date, "visualiza"), "videos tab: the views never land in the date field");
    }
    check(videos == 8, "videos tab: all 8 cards checked");
    check(p.items[0].views == "339 visualizações" && p.items[0].date == "há 1 hora", "videos tab: first card, single metadata row");
    check(p.items[1].views.rfind("35", 0) == 0 && p.items[1].date == "há 3 dias", "videos tab: card behind a collaboration row");
    auto w = wire(p);
    check(has(w, "\thá 1 hora\t0\t339 visualizações\t"), "videos tab: wire carries date then views");
  }
  {  // aba Ao vivo: "9,5 mil visualizações • Transmitido há 6 meses"
    auto p = load(dir, "channel-live.json");
    check(p.items.size() == 8, "live tab: 8 cards");
    for (const auto& it : p.items) {
      check(has(it.views, "visualiza"), "live tab: views (" + it.id + ")");
      check(it.date.rfind("Transmitido há ", 0) == 0, "live tab: date keeps 'Transmitido há' (" + it.id + ": '" + it.date + "')");
    }
  }
  {  // aba Playlists: "Playlist" e "Ver playlist completa" são links, não data; a contagem sai do selo da capa
    auto p = load(dir, "channel-playlists.json");
    check(p.items.size() == 8, "playlists tab: 8 cards");
    for (const auto& it : p.items) {
      check(it.type == "playlist", "playlists tab: card type");
      check(it.date.empty(), "playlists tab: the 'Playlist' link text is not a date (" + it.id + ": '" + it.date + "')");
      check(has(it.views, "vídeo"), "playlists tab: video count from the cover badge (" + it.id + ": '" + it.views + "')");
    }
  }
  {  // aba Início: linha do canal (verificado) + linha com ícone: já funcionava e continua igual
    auto p = load(dir, "channel.json");
    int videos = 0;
    for (const auto& it : p.items) if (it.type == "video") {
      ++videos;
      check(!it.views.empty() && !it.date.empty() && it.views != it.date, "home tab: views and date both present and distinct (" + it.id + ")");
    }
    check(videos > 0, "home tab has videos");
    for (const auto& it : p.items) if (it.type == "video" && it.title.find("Gemini 3.7 Flash") != string::npos && it.title.rfind("Apresentando", 0) == 0)
      check(it.date == "há 3 meses" && has(it.views, "visualiza") && it.channel.rfind("Google for Developers", 0) == 0, "home tab: collaboration credit row is the channel, not the date");
  }
  {  // busca (fora da página de canal): o parse fica IDÊNTICO ao da base (core ed1cc27); curso e playlist reais de search-public.json
    J data; check(parse(read(dir + "/../../search/fixtures", "search-public.json"), data), "search-public parses");
    Page p = decode(data, false);
    auto by = [&](const string& id) -> const Item& { for (const auto& it : p.items) if (it.id.rfind(id, 0) == 0) return it; check(false, "search item " + id); return p.items[0]; };
    const auto& a = by("PLUBR4s0w2cG1k"), &b = by("PLAudUnJeNg4sC"), &c = by("PLxI8Can9yAHd7"), &d = by("PL_my-TwWaWBix");
    check(a.channel.empty() && a.views == "Astronomia - Origens · 2:03" && a.date == "Origens NT", "search playlist: channel/views/date as in the base");
    check(b.channel == "Canal USP" && b.views.empty() && b.date.empty(), "search course keeps its channel (Canal USP), no lesson count invented");
    check(c.channel.empty() && c.date == "UNIVESP", "search playlist 2: date as in the base");
    check(d.channel == "Astrofísica para Todos" && d.views.empty() && d.date.empty(), "search course: channel is the channel, never the description");
  }
  {  // linhas sintéticas (forma não gravada): a linha de visualizações nunca vira canal nem perde para a de membros, 3 partes ficam como na base
    auto make = [&](const string& rows) { J v; check(parse(R"({"contentId":"IIIIIIIIIII","contentType":"LOCKUP_CONTENT_TYPE_VIDEO","metadata":{"lockupMetadataViewModel":{"title":{"content":"T"},"metadata":{"contentMetadataViewModel":{"metadataRows":[)" + rows + R"(]}}}}})", v), "synthetic lockup parses"); return item(v, "lockupViewModel", false, ""); };
    auto it = make(R"({"metadataParts":[{"text":{"content":"339 visualizações"}},{"text":{"content":"há 1 hora"}}]},{"metadataParts":[{"text":{"content":"Somente para membros"}}]})");
    check(it.channel.find("339") == string::npos && it.date != "Somente para membros", "views row followed by a members row is not a channel credit");
    auto three = make(R"({"metadataParts":[{"text":{"content":"339 visualizações"}},{"text":{"content":"há 1 hora"}},{"text":{"content":"Legendas"}}]})");
    check(three.date != "Legendas" || three.views.empty(), "three-part single row is left as the base reads it (no guess)");
  }
  {  // cabeçalho em que inscritos e vídeos vêm numa parte só, separados por um ícone (attachmentRuns de comprimento 0): "25.9M407"
    const string head = R"({"contents":{},"header":{"pageHeaderRenderer":{"content":{"pageHeaderViewModel":{"title":{"dynamicTextViewModel":{"text":{"content":"Canal"}}},"metadata":{"contentMetadataViewModel":{"metadataRows":[{"metadataParts":[{"text":{"content":"@kurzgesagt"}},{"text":{"content":"25.9M407","attachmentRuns":[{"startIndex":5,"length":0,"element":{"type":{"imageType":{"image":{"sources":[{"customImageSource":{"youtubeIconSource":{"clientResource":{"icon":"YTICON_OUTLINE_VIDEO_S24"}}}}]}}}}}]},"accessibilityLabel":"25.9 million subscribers, 407 videos"}]}]}}}}}}})";
    J v; check(parse(head, v), "icon-split header parses");
    auto p = decode(v, false);
    check(p.subtitle == "@kurzgesagt \xc2\xb7 25.9M subscribers \xc2\xb7 407 videos", "header: subscribers and videos split with labels (got '" + p.subtitle + "')");
    string pt = head; pt.replace(pt.find("25.9 million subscribers, 407 videos"), 36, "2,69 milhões de inscritos, 6,1 mil vídeos"); pt.replace(pt.find("25.9M407"), 8, "2,69 mi6,1 mil");
    pt.replace(pt.find("\"startIndex\":5"), 14, "\"startIndex\":7");
    J w; check(parse(pt, w), "pt icon-split header parses");
    check(decode(w, false).subtitle == "@kurzgesagt \xc2\xb7 2,69 mi inscritos \xc2\xb7 6,1 mil vídeos", "header pt: last word of each accessibility segment is the label (got '" + decode(w, false).subtitle + "')");
  }
  std::cout << "ok " << checks << " checks\n";
}
