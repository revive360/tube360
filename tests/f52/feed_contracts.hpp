#pragma once

static std::string feedFixture() {
  std::ifstream file(std::filesystem::path(__FILE__).parent_path()/"fixtures/feeds.json");
  require(bool(file),"mixed feed fixture exists");
  return {std::istreambuf_iterator<char>(file),{}};
}
struct FeedMock : yt::Transport {
  std::string body=feedFixture(), nextBody, expectedBrowse, cursor="F52_NEXT";
  bool account=false;
  int posts=0, continuations=0;
  yt::Response request(const std::string& url,const std::string& body={},bool=false) override { return send({url,body}); }
  yt::Response send(const yt::Request& r) override {
    using namespace yt::catalog;
    if (r.body.empty()) {
      require(!account && r.url=="https://www.youtube.com/","public WEB bootstrap only");
      return {200,R"(<script>ytcfg.set({"INNERTUBE_CONTEXT":{"client":{"clientName":"WEB","clientVersion":"fixture"}}})</script>)"};
    }
    require(r.url.starts_with("https://www.youtube.com/youtubei/v1/"),"feed transport rejects unrelated endpoints");
    J data; require(parse(r.body,data),"feed request JSON");
    bool bearer=std::find(r.headers.begin(),r.headers.end(),"Authorization: Bearer F52_ACCESS")!=r.headers.end();
    require(bearer==account,"public feed anonymous, account feed uses fictional Bearer");
    ++posts;
    if (!str(data,"continuation").empty()) {
      require(str(data,"continuation")==cursor && !nextBody.empty(),"continuation cursor belongs to feed");
      ++continuations; return {200,nextBody};
    }
    auto browse=str(data,"browseId");
    if (browse=="FEchannels") return {200,R"({"contents":[{"channelRenderer":{"channelId":"UC0000000000000000000001","title":{"simpleText":"Fixture channel"}}}]})"};
    if (!expectedBrowse.empty()) require(browse==expectedBrowse,"account feed browse ID");
    return {200,body};
  }
};
static void seedFeedAccount(const std::string& path) {
  std::ofstream file(path);
  file<<R"({"access_token":"F52_ACCESS","refresh_token":"F52_REFRESH","expires_at":5000,"client":{"client_id":"fixture-client","client_secret":"fixture-secret"},"name":"F52 fixture"})";
}
static Feed parseNativeFeed(const yt::AccountReply& reply) {
  require(reply.ok(),"native account feed succeeds");
  Feed feed; parseFeed(std::vector<uint8_t>(reply.body.begin(),reply.body.end()),feed);
  require(feed.error==K::None,"native feed wire parses"); return feed;
}
// Mais de 500 envios (#6): cada cartão de "Seus vídeos" registra a própria miniatura. As chaves precisam continuar resolvendo
// depois de mais de mil registros na sessão; com a ordem de texto ("~yt1000" < "~yt101") a chave recém-criada era a primeira a sair.
struct ManyUploads : yt::Transport {
  int posts=0;
  yt::Response request(const std::string& url,const std::string& body={},bool=false) override { return send({url,body}); }
  yt::Response send(const yt::Request& r) override {
    using namespace yt::catalog;
    J data; require(parse(r.body,data),"uploads request JSON");
    auto cursor=str(data,"continuation");
    require(!cursor.empty() || str(data,"browseId")=="FEmy_videos","many uploads: browse FEmy_videos or its cursor");
    int page=cursor.empty() ? 0 : std::atoi(cursor.c_str()+7);
    ++posts;
    std::string items;
    for (int i=0;i<30;++i) {
      char id[16]; std::snprintf(id,sizeof(id),"f83big%05d",page*30+i);
      items+=std::string(i ? "," : "")+R"({"tileRenderer":{"contentType":"TILE_CONTENT_TYPE_VIDEO","contentId":")"+id+R"(","header":{"tileHeaderRenderer":{"thumbnail":{"thumbnails":[{"url":"https://i.ytimg.com/vi/)"+id+R"(/hqdefault.jpg?sqp=F83BIG","width":336,"height":188}]}}},"metadata":{"tileMetadataRenderer":{"title":{"simpleText":"Envio )"+id+R"("}}},"onSelectCommand":{"watchEndpoint":{"videoId":")"+id+R"("}}}})";
    }
    return {200,R"({"contents":{"tvBrowseRenderer":{"content":{"tvSurfaceContentRenderer":{"content":{"gridRenderer":{"items":[)"+items+
      R"(],"continuations":[{"nextContinuationData":{"continuation":"F83_BIG)"+std::to_string(page+1)+R"("}}]}}}}}}})"};
  }
};
static void manyUploadsContract(const std::string& dir) {
  const std::string path=dir+"uploads-many-token.json"; seedFeedAccount(path);
  ManyUploads net; yt::ConsoleAccount account(net,path);
  size_t seen=0;
  for (int offset=0;offset<=1000;offset+=24) {
    auto reply=account.request("/api/nav?kind=uploads&offset="+std::to_string(offset),1000,10);
    NavPage page; page.kind="uploads";
    require(reply.ok() && Navigation::parse(reply.body,page) && !page.items.empty(),"many uploads: every page of a long channel parses");
    char first[16]; std::snprintf(first,sizeof(first),"f83big%05d",offset);
    require(page.items[0].id==first,"many uploads: pages follow the channel order");
    for (const auto& item:page.items) {
      require(item.image.rfind("~yt",0)==0,"many uploads: own thumbnail key");
      require(!account.pictureUrl(item.image).empty(),"many uploads: the thumbnail key of the page just listed still resolves");
    }
    seen+=page.items.size();
  }
  require(seen>=1000,"many uploads: more than a thousand uploads listed");
  std::cout<<"PASS many uploads: "<<seen<<" cards over "<<net.posts<<" requests, every listed thumbnail key resolves\n";
}
static std::string uploadsFixture(const char* name) {
  std::ifstream file(std::filesystem::path(__FILE__).parent_path()/"fixtures"/name);
  require(bool(file),"uploads fixture exists");
  return {std::istreambuf_iterator<char>(file),{}};
}
// "Seus vídeos" (#6): browse `FEmy_videos` do cliente de TV com o Bearer da conta. Tudo inventado (canal, títulos, ids f83upl…);
// só a estrutura é a que projetos abertos leem da resposta real: tvBrowseRenderer > gridRenderer > tileRenderer + nextContinuationData.
static void uploadsContract(const std::string& dir) {
  const std::string path=dir+"uploads-token.json"; seedFeedAccount(path);
  require(yt::ConsoleAccount::supports("/api/nav?kind=uploads") && !yt::ConsoleAccount::supports("/api/feed?kind=uploads") && !yt::ConsoleAccount::supports("/api/nav/play?kind=uploads"),
          "uploads is a native account listing, not a feed or a play queue");
  {  // conta fechada: nada de rede
    FeedMock none; none.account=true; yt::ConsoleAccount account(none,dir+"uploads-no-such-token.json");
    require(account.request("/api/nav?kind=uploads",1000,10).error=="signed_out" && none.posts==0,"uploads needs the account and sends nothing without it");
  }
  FeedMock net; net.account=true; net.expectedBrowse="FEmy_videos"; net.cursor="F83_NEXT";
  net.body=uploadsFixture("uploads.json"); net.nextBody=uploadsFixture("uploads-next.json");
  yt::ConsoleAccount account(net,path);
  auto reply=account.request("/api/nav?kind=uploads&lang=en",1000,10);
  NavPage page; page.kind="uploads";
  require(reply.ok() && Navigation::parse(reply.body,page),"uploads listing parses in the real navigation");
  require(net.posts==2 && net.continuations==1,"the short first page is filled from the continuation (browse FEmy_videos + one cursor)");
  require(!page.more && page.items.size()==5,"4 videos + 1 Short; the channel tile is dropped and the repeated video is skipped");
  const char* ids[]={"f83upl00001","f83upl00002","f83upl00003","f83upl00004","f83upl00005"};
  for (size_t i=0;i<5;++i) require(page.items[i].type=="video" && page.items[i].id==ids[i],"uploads keep the channel's order and only videos");
  require(page.items[0].title=="Ensaio da banda no quintal, take 3" && page.items[0].channel=="Estúdio Quintal" && page.items[0].duration==754,"title, channel and 12:34 -> 754 s");
  require(page.items[2].duration==3730 && page.items[1].duration==485,"1:02:10 -> 3730 s");
  require(page.items[4].shortForm && !page.items[3].shortForm,"the Short overlay marks the Short");
  // miniatura do próprio cartão (vídeo privado não tem a pública por id): a estática maior, nunca o id
  for (const auto& item:page.items) require(item.image.rfind("~yt",0)==0,"upload thumbnails come from the account's own tile");
  require(account.pictureUrl(page.items[0].image)=="https://i.ytimg.com/vi/f83upl00001/hqdefault.jpg?sqp=F83FIXTURE336&rs=F83FIXTURE336","largest still of the tile header");
  page.grid(4,false);
  require(page.rows.size()==2 && !page.rows[0].shorts && page.rows[0].items.size()==4 && page.rows[1].shorts && page.rows[1].items.size()==1,"grid: a row of videos and the Short row");
  page.grid(4,true);
  require(page.rows.size()==1 && page.rows[0].items.size()==4,"hide-Shorts setting applies to uploads like every other grid");
  // de volta: a lista fica em cache por 5 min
  auto again=account.request("/api/nav?kind=uploads&lang=en",1001,11);
  require(again.ok() && again.body==reply.body && net.posts==2,"second open inside 5 min reuses the cached list");
  {  // sem envios (ou sem vídeos): resposta válida e vazia, nunca erro
    FeedMock empty; empty.account=true; empty.expectedBrowse="FEmy_videos"; empty.body=uploadsFixture("uploads-empty.json");
    yt::ConsoleAccount none(empty,path);
    NavPage blank; blank.kind="uploads"; auto r=none.request("/api/nav?kind=uploads",1000,10);
    require(r.ok() && Navigation::parse(r.body,blank) && blank.items.empty() && !blank.more && empty.posts==1,"an empty grid is an empty page, not an error");
  }
  {  // Biblioteca: o atalho entra depois de Histórico e Assistir mais tarde, antes de Mixes e das playlists
    FeedMock lib; lib.account=true; yt::ConsoleAccount libAccount(lib,path);
    auto r=libAccount.request("/api/nav?kind=library&lang=en",1000,10);
    require(r.ok(),"library reply");
    gfx::Gfx g; g.fonts.resize(ui::F_BADGE+1);
    for (auto& font:g.fonts) { font.size=20; font.lineH=24; for (unsigned cp=32;cp<127;++cp) font.glyphs[cp].adv=10; }
    // árabe fica de fora: o desenho de texto árabe carrega fonte real (coberto pelo teste visual lang=ar e por bench/arabic)
    for (auto lang:{i18n::Lang::EN,i18n::Lang::PT,i18n::Lang::ES}) {
      Navigation nav; NavPage p; p.kind="library"; p.stamp=7; nav.pages.push_back(p);
      Result result; result.stamp=7; result.localAccount=true; result.feed.title=r.body; nav.arrived(result,g,lang);
      const auto& items=nav.page().items;
      require(nav.page().error.empty() && items.size()>4,"library arrives with the shortcuts and the account's items");
      require(items[0].type=="history" && items[1].type=="later" && items[2].type=="uploads" && items[3].type=="mixes","Your videos sits with the account shortcuts: History, Watch later, Your videos, Mixes");
      require(items[2].id=="UPLOADS" && items[2].image=="local:uploads" && items[2].title==i18n::get(lang,K::YourVideos) && !items[2].titleLines.empty(),"shortcut: id, local art, title in the interface language");
      require(items[4].type!="uploads" && items[4].type!="mixes","the account's own items follow the shortcuts");
    }
    require(std::string(i18n::get(i18n::Lang::EN,K::YourVideos))=="Your videos" && std::string(i18n::get(i18n::Lang::PT,K::YourVideos))=="Seus vídeos" && std::string(i18n::get(i18n::Lang::ES,K::YourVideos))=="Tus videos","Your videos label, en/pt/es");
    NavPage u; u.kind="uploads"; require(Navigation::titleKey(u)==K::YourVideos,"the uploads page is titled Your videos");
  }
  for (auto lang:{i18n::Lang::EN,i18n::Lang::PT,i18n::Lang::ES,i18n::Lang::AR})
    for (auto key:{K::YourVideos,K::NoUploads})
      require(*i18n::get(lang,key) && (lang!=i18n::Lang::AR || i18n::arabic(key)),"uploads strings translated in all four languages");
  manyUploadsContract(dir);
  std::cout<<"PASS uploads: FEmy_videos listing, continuation, dedupe, videos only, own thumbnails, Shorts row, empty page, Library shortcut order, four languages\n";
}
static void feedContract(const std::string& dir) {
  FeedMock web; yt::Client client(web);
  for (auto page:{client.home(),client.search("F52 fixture")}) {
    require(page.error.empty() && page.cards.size()==33,"public Home/search retain all 33 videos and Shorts");
    require(std::count_if(page.cards.begin(),page.cards.end(),[](const auto& c){return c.shortForm;})==13,"both Short renderers retained without duration heuristic");
    require(page.cards[4].id=="f52vid00101" && page.cards[4].title=="Short 101" && page.cards[9].shortForm,"legacy endpoint/headline and modern onTap/overlay");
  }
  auto next=client.next("f52vid00101");
  require(next.cards.size()==32 && std::count_if(next.cards.begin(),next.cards.end(),[](const auto& c){return c.shortForm;})==12,"public next excludes current Short and preserves remaining markers");
  std::cout<<"PASS public feeds: 33 cards, 13 Shorts; WEB Home/search/next, both onTap forms\n";
  for (auto [kind,browse]:{std::pair{"home","FEwhat_to_watch"},{"subs","FEsubscriptions"},{"history","FEhistory"},{"later","VLWL"}}) {
    const std::string path=dir+kind+"-token.json"; seedFeedAccount(path);
    FeedMock net; net.account=true; net.expectedBrowse=browse; yt::ConsoleAccount account(net,path);
    auto feed=parseNativeFeed(account.request(std::string("/api/feed?kind=")+kind,1000,10));
    require(feed.items.size()==24 && feed.more,"first native page retains raw 24-item offset and has more");
    require(std::count_if(feed.items.begin(),feed.items.end(),[](const auto& v){return v.shortForm;})==13,"13 Shorts survive native wire");
    int selected=0; feed.layout.build(feed.items,selected,4,false);
    require(feed.layout.rows[1].shorts && feed.layout.rows[1].items.size()==13,"native Home/feed groups Shorts at first Short");
    auto reply=account.request(std::string("/api/feed?kind=")+kind+"&offset=24",1001,11);
    require(reply.ok(),"second native page succeeds");
    parseFeed(std::vector<uint8_t>(reply.body.begin(),reply.body.end()),feed);
    require(feed.items.size()==33 && !feed.more && net.posts==1,"cached second page preserves all source indices and ends pagination");
    selected=4; feed.layout.build(feed.items,selected,4,true);
    size_t count=0; for (const auto& row:feed.layout.rows) { require(!row.shorts,"hide has no Short row"); count+=row.items.size(); }
    require(count==20 && selected==5 && feed.items.size()==33,"hide repairs focused Short without deleting raw feed items");
    std::cout<<"PASS account "<<kind<<": 24+9 raw items, 13 Shorts in row, 20 ordinary videos in hide\n";
  }
  const std::string path=dir+"subscriptions-token.json"; seedFeedAccount(path);
  FeedMock net; net.account=true; net.expectedBrowse="FEsubscriptions"; yt::ConsoleAccount account(net,path);
  auto reply=account.request("/api/nav?kind=subscriptions",1000,10);
  NavPage page; page.kind="subscriptions";
  require(reply.ok() && Navigation::parse(reply.body,page),"native subscriptions listing parses");
  page.grid(4,false);
  require(!page.channels.empty() && page.rows[1].shorts && page.rows[1].items.size()==13,"native subscriptions keeps channel strip and Short row");
  page.grid(4,true); require(std::none_of(page.rows.begin(),page.rows.end(),[](const auto& row){return row.shorts;}),"native subscription listing obeys hide");
  FeedMock continuation; continuation.account=true; continuation.expectedBrowse="FEwhat_to_watch";
  continuation.body=R"({"contents":[)";
  for (int i=0;i<24;++i) {
    if (i) continuation.body+=",";
    continuation.body+="{\"reelItemRenderer\":{\"videoId\":\"f52vid"+std::to_string(10100+i)+"\",\"headline\":{\"simpleText\":\"Short\"}}}";
  }
  continuation.body+=R"(,{"continuationCommand":{"token":"F52_NEXT"}}]})";
  continuation.nextBody=R"({"contents":[{"videoRenderer":{"videoId":"f52vid00001","title":{"simpleText":"Visible after hidden page"}}},{"reelItemRenderer":{"videoId":"f52vid10200","headline":{"simpleText":"New Short"}}},{"reelItemRenderer":{"videoId":"f52vid10100","headline":{"simpleText":"Duplicate"}}}]})";
  yt::ConsoleAccount continued(continuation,path);
  auto feed=parseNativeFeed(continued.request("/api/feed?kind=home",1000,10));
  int selected=0; feed.layout.build(feed.items,selected,4,true);
  require(feed.items.size()==24 && feed.layout.rows.empty() && feed.more,"all-hidden first page retains cursor for automatic continuation");
  auto tail=continued.request("/api/feed?kind=home&offset=24",1001,11);
  require(tail.ok(),"all-hidden page can continue"); parseFeed(std::vector<uint8_t>(tail.body.begin(),tail.body.end()),feed);
  feed.layout.build(feed.items,selected,4,true);
  require(feed.items.size()==26 && !feed.more && continuation.continuations==1 && feed.layout.rows.size()==1 && selected==24,"continuation deduplicates Shorts and exposes ordinary video without offset drift");
  std::cout<<"PASS account continuation: 24 hidden Shorts -> video at raw index 24; duplicate skipped; more=0\n";
  // Início da conta (TVHTML5): prateleiras `shelfRenderer` com o título em `shelfHeaderRenderer.avatarLockup`, cada uma com
  // 5 `tileRenderer`; a próxima página vem por `nextContinuationData`. Tudo inventado, só a estrutura é a do YouTube.
  {
    auto tile=[](const std::string& id,const std::string& title,const std::string& channel,const std::string& length) {
      return "{\"tileRenderer\":{\"style\":\"TILE_STYLE_YTLR_DEFAULT\",\"contentType\":\"TILE_CONTENT_TYPE_VIDEO\",\"contentId\":\""+id+"\","
             "\"header\":{\"tileHeaderRenderer\":{\"thumbnailOverlays\":[{\"thumbnailOverlayTimeStatusRenderer\":{\"text\":{\"simpleText\":\""+length+"\"},\"style\":\"DEFAULT\"}}]}},"
             "\"metadata\":{\"tileMetadataRenderer\":{\"title\":{\"simpleText\":\""+title+"\"},\"lines\":[{\"lineRenderer\":{\"items\":[{\"lineItemRenderer\":{\"text\":{\"runs\":[{\"text\":\""+channel+"\"}]}}}]}}]}},"
             "\"onSelectCommand\":{\"watchEndpoint\":{\"videoId\":\""+id+"\"}}}}";
    };
    auto shelf=[&](const std::string& title,const std::string& prefix) {
      std::string items;
      for (int i=0;i<5;++i) { if (i) items+=","; items+=tile(prefix+std::to_string(1000+i).substr(1),title+" item "+std::to_string(i+1),"Canal "+prefix,"3:0"+std::to_string(i)); }
      return "{\"shelfRenderer\":{\"headerRenderer\":{\"shelfHeaderRenderer\":{\"avatarLockup\":{\"avatarLockupRenderer\":{\"title\":{\"runs\":[{\"text\":\""+title+"\"}]}}}}},"
             "\"content\":{\"horizontalListRenderer\":{\"items\":["+items+"]}}}}";
    };
    FeedMock shelves; shelves.account=true; shelves.expectedBrowse="FEwhat_to_watch";
    shelves.body=R"({"contents":{"tvBrowseRenderer":{"content":{"tvSurfaceContentRenderer":{"content":{"sectionListRenderer":{"contents":[)"+
        shelf("Prateleira A","f61shlfA")+","+shelf("Prateleira B","f61shlfB")+R"(],"continuations":[{"nextContinuationData":{"continuation":"F52_NEXT"}}]}}}}}}})";
    shelves.nextBody=R"({"continuationContents":{"sectionListContinuation":{"contents":[)"+shelf("Prateleira C","f61shlfC")+"]}}}";
    yt::ConsoleAccount home(shelves,path);
    auto feed=parseNativeFeed(home.request("/api/feed?kind=home",1000,10));
    // A conta pede a continuação sozinha enquanto a página (24 itens) não enche: 2 prateleiras + 1 da continuação.
    require(feed.items.size()==15 && !feed.more && shelves.continuations==1,"Home shelves: first page fills from the continuation (5+5+5 tiles)");
    require(feed.items[0].section.empty() && feed.items[4].section.empty() && feed.items[5].section=="Prateleira B" && feed.items[10].section=="Prateleira C","Home shelves: the personal (first) shelf travels without a title, the theme shelves keep theirs as section on the wire");
    require(feed.items[0].dur==180 && feed.items[0].channel=="Canal f61shlfA","Home shelves: duration and channel come from the tile");
    int selected=0; feed.layout.build(feed.items,selected,4,false,2);
    require(feed.layout.rows.size()==4 && !feed.layout.rows[0].carousel && feed.layout.rows[0].heading.empty() && feed.layout.rows[0].items.size()==4 && feed.layout.rows[1].items.size()==1 && feed.layout.rows[2].carousel && feed.layout.rows[2].heading=="Prateleira B" && feed.layout.rows[3].heading=="Prateleira C","Home shelves: the personal shelf is a plain grid, each theme shelf one scrolling row with its title");
    for (int i=0;i<5;++i) feed.items[(size_t)i].section="Prateleira A";  // o motor das fileiras rolantes não mudou: com as três prateleiras tituladas segue o de antes
    feed.layout.gridSize=-1;  // o ItemGrid só reconstrói quando tamanho, colunas ou modo mudam: aqui só o texto de `section` mudou
    feed.layout.build(feed.items,selected,4,false,2);
    require(feed.layout.rows.size()==3 && feed.layout.rows[0].carousel && feed.layout.rows[0].items.size()==5 && feed.layout.rows[0].heading=="Prateleira A" && feed.layout.rows[1].heading=="Prateleira B" && feed.layout.rows[2].heading=="Prateleira C","Home shelves: one scrolling row per shelf, in YouTube's order, with its title");
    feed.layout.build(feed.items,selected,4,false,0);
    require(feed.layout.rows.size()==4 && feed.layout.rows[0].heading.empty(),"Home shelves: without grouping the list stays a plain grid");
    feed.layout.build(feed.items,selected,4,false,2);
    // cada prateleira guarda a própria posição: descer cai na posição da outra prateleira, e voltar devolve a posição anterior
    selected=0; feed.layout.moveGrid(selected,1,0); feed.layout.moveGrid(selected,1,0); feed.layout.moveGrid(selected,0,1);
    require(selected==5,"Home shelves: moving down lands on the next shelf's own position (still the first card)");
    feed.layout.moveGrid(selected,1,0); feed.layout.moveGrid(selected,0,-1);
    require(selected==2 && feed.layout.rows[0].column==2 && feed.layout.rows[1].column==1,"Home shelves: moving back up restores the first shelf's position; the second keeps its own");
    feed.layout.moveGrid(selected,0,1);
    require(selected==6,"Home shelves: the second shelf resumes where it was left");
    {  // um Short no meio ou no começo do dia não pode esconder o título do dia (#29)
      std::vector<Video> day; auto add=[&](const char* id,const char* section,bool shortForm) { Video v; v.id=id; v.section=section; v.shortForm=shortForm; day.push_back(v); };
      add("f61dayvid01","Hoje",false); add("f61dayshr01","Hoje",true); add("f61dayvid02","Hoje",false);
      add("f61dayshr02","Ontem",true); add("f61dayvid03","Ontem",false);
      ItemGrid grid; int sel=0; grid.build(day,sel,4,false,1);
      int headings=0; for (const auto& row:grid.rows) headings+=!row.heading.empty();
      require(headings==2 && grid.rows[0].heading=="Hoje","History days: a Short between videos of one day adds no heading, and the next day still gets its own");
    }
    {  // ao vivo só com a marca explícita; estreia agendada e vídeo sem duração nunca viram "AO VIVO" (nav e feed da conta)
      FeedMock live; live.account=true; live.expectedBrowse="FEsubscriptions";
      live.body=R"({"contents":[{"videoRenderer":{"videoId":"f61livvid01","title":{"simpleText":"Live"},"thumbnailOverlays":[{"thumbnailOverlayTimeStatusRenderer":{"style":"LIVE","text":{"simpleText":"LIVE"}}}]}},{"videoRenderer":{"videoId":"f61livvid02","title":{"simpleText":"No length"}}},{"videoRenderer":{"videoId":"f61livvid03","title":{"simpleText":"Normal"},"lengthText":{"simpleText":"4:05"}}}]})";
      yt::ConsoleAccount account(live,path);
      auto reply=account.request("/api/nav?kind=subscriptions",1000,10);
      NavPage page; page.kind="subscriptions";
      require(reply.ok() && Navigation::parse(reply.body,page) && page.items.size()==3,"live fixture lists three videos");
      require(page.items[0].duration==0 && page.items[1].duration==-1 && page.items[2].duration==245,"nav: LIVE marker -> 0 (live), no length -> -1 (unknown), 4:05 -> 245");
      auto feed=parseNativeFeed(account.request("/api/feed?kind=subs",1001,11));
      require(feed.items.size()==3 && feed.items[0].live && !feed.items[1].live && feed.items[1].dur==-1 && !feed.items[2].live && feed.items[2].dur==245,"feed wire: live flag only with the marker");
    }
    {  // Histórico WEB: o título do dia vem em itemSectionRenderer.header.itemSectionHeaderRenderer
      FeedMock days; days.account=true; days.expectedBrowse="FEhistory";
      days.body=R"({"contents":[{"itemSectionRenderer":{"header":{"itemSectionHeaderRenderer":{"title":{"simpleText":"Hoje"}}},"contents":[{"videoRenderer":{"videoId":"f61hisvid01","title":{"simpleText":"A"}}}]}},{"itemSectionRenderer":{"header":{"itemSectionHeaderRenderer":{"title":{"simpleText":"Ontem"}}},"contents":[{"videoRenderer":{"videoId":"f61hisvid02","title":{"simpleText":"B"}}}]}}]})";
      yt::ConsoleAccount account(days,path);
      NavPage page; page.kind="history"; auto reply=account.request("/api/nav?kind=history",1000,10);
      require(reply.ok() && Navigation::parse(reply.body,page) && page.items.size()==2 && page.items[0].section=="Hoje" && page.items[1].section=="Ontem","History: day headings from itemSectionHeaderRenderer reach the NavItem section");
    }
    std::cout<<"PASS account home shelves: titled scrolling rows from the TV Home, continuation appends\n";
  }
  FeedMock variants; variants.account=true; variants.expectedBrowse="FEwhat_to_watch";
  variants.body=R"({"contents":[{"tileRenderer":{"contentId":"f52vid00201","onSelectCommand":{"watchEndpoint":{"videoId":"f52vid00201"}},"metadata":{"tileMetadataRenderer":{"title":{"simpleText":"TV Short"}}},"header":{"tileHeaderRenderer":{"thumbnailOverlays":[{"thumbnailOverlayTimeStatusRenderer":{"style":"SHORTS"}}]}}}},{"videoRenderer":{"videoId":"f52vid00202","title":{"simpleText":"Badge Short"},"badges":[{"metadataBadgeRenderer":{"style":"BADGE_STYLE_TYPE_SHORTS"}}]}},{"videoRenderer":{"videoId":"f52vid00203","title":{"simpleText":"Upcoming"},"isUpcoming":true}},{"reelItemRenderer":{"videoId":"f52vid00204","headline":{"simpleText":"Unplayable"},"isPlayable":false}}]})";
  yt::ConsoleAccount tv(variants,path); auto legacy=parseNativeFeed(tv.request("/api/feed?kind=home",1000,10));
  require(legacy.items.size()==2 && legacy.items[0].shortForm && legacy.items[1].shortForm,"TV Short styles are marked while upcoming/unplayable stay excluded");
  FeedMock channel; channel.account=true; channel.expectedBrowse="UC0000000000000000000001";
  channel.body=R"({"contents":[{"shelfRenderer":{"title":{"simpleText":"Videos"},"content":{"items":[{"videoRenderer":{"videoId":"f52vid00001","title":{"simpleText":"Video"}}}]}}},{"shelfRenderer":{"title":{"simpleText":"Shorts"},"content":{"items":[{"reelItemRenderer":{"videoId":"f52vid00101","headline":{"simpleText":"Channel Short"}}}]}}}]})";
  yt::ConsoleAccount channelAccount(channel,path); auto shorts=channelAccount.request("/api/nav?kind=channel&id=UC0000000000000000000001&tab=shorts",1000,10);
  NavPage tab; tab.kind="channel"; tab.tab="shorts";
  require(shorts.ok() && Navigation::parse(shorts.body,tab),"native channel Shorts listing parses"); tab.grid(4,true);
  require(tab.items.size()==1 && tab.items[0].shortForm && tab.rows.size()==1 && tab.rows[0].shorts,"native channel Shorts tab remains available in hide mode");
  std::cout<<"PASS account listings: subscription channels, TV overlays/badges, playability and channel Shorts tab\n";
  uploadsContract(dir);
}
