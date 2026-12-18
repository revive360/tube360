// F86 (rodada 0.4.1, leva 2): contratos de telas e textos. Incluído por contracts.cpp (que inclui o main.cpp do produto).
#pragma once
#include <set>
#include <string>

// P10: a fileira de Shorts não deixa a fileira de vídeos de cima incompleta (um Short no 4º item deixava a 1ª fileira com 3 de 4).
static void f86GridContract() {
  auto make=[](const std::string& pattern) {
    std::vector<Video> items;
    for (char c:pattern) { Video v; v.id="f86g"+std::to_string(items.size()); v.shortForm=c=='S'; items.push_back(v); }
    return items;
  };
  auto rowOf=[](const ItemGrid& grid,std::initializer_list<int> want) {
    for (size_t r=0;r<grid.rows.size();++r) if (grid.rows[r].items==std::vector<int>(want)) return (int)r;
    return -1;
  };
  {  // 3 vídeos, 2 Shorts, vídeos: a 1ª fileira fecha com o 6º item e os Shorts descem para depois dela
    auto items=make("VVVSSVVVVVVV"); ItemGrid grid; int sel=0; grid.build(items,sel,4,false);
    require(grid.rows.size()==4 && grid.rows[0].items==std::vector<int>({0,1,2,5}) && !grid.rows[0].shorts,"grid: the first row of videos is completed before the Shorts row");
    require(grid.rows[1].shorts && grid.rows[1].items==std::vector<int>({3,4}),"grid: the Shorts row comes right after the completed row");
    require(grid.rows[2].items==std::vector<int>({6,7,8,9}) && grid.rows[3].items==std::vector<int>({10,11}),"grid: videos after the Shorts row keep filling rows of 4");
    bool every=true; for (size_t i=0;i<items.size();++i) every&=grid.itemRows[i]>=0; require(every,"grid: every item sits in a row");
    sel=2; grid.moveGrid(sel,0,1); require(grid.rows[(size_t)grid.gridRow(sel)].shorts,"grid: down from the first row reaches the Shorts row");
    grid.moveGrid(sel,0,1); require(sel>=6 && !grid.rows[(size_t)grid.gridRow(sel)].shorts,"grid: down from the Shorts row reaches the next videos");
  }
  {  // um Short logo no começo continua abrindo a lista; Short depois de fileira cheia fica no lugar
    auto items=make("SVVVVSVV"); ItemGrid grid; int sel=0; grid.build(items,sel,4,false);
    require(grid.rows[0].shorts && grid.rows[0].items==std::vector<int>({0,5}),"grid: a leading Short opens the list; later Shorts join its row");
    items=make("VVVVSVV"); ItemGrid full; sel=0; full.build(items,sel,4,false);
    require(full.rows.size()==3 && full.rows[0].items.size()==4 && full.rows[1].shorts && full.rows[1].items==std::vector<int>({4}),"grid: after a full row the Shorts row opens in place");
  }
  {  // Shorts no fim da lista com a fileira ainda incompleta: entram no fim, nada se perde
    auto items=make("VVSS"); ItemGrid grid; int sel=0; grid.build(items,sel,4,false);
    require(grid.rows.size()==2 && grid.rows[0].items==std::vector<int>({0,1}) && grid.rows[1].shorts && grid.rows[1].items==std::vector<int>({2,3}),"grid: trailing Shorts are placed after the last incomplete row");
  }
  {  // 2 colunas (480p) e 3 (texto grande)
    auto items=make("VSVVVV"); ItemGrid two; int sel=0; two.build(items,sel,2,false);
    require(rowOf(two,{0,2})==0 && two.rows[1].shorts && rowOf(two,{3,4})==2,"grid: 2 columns complete the row too");
  }
  {  // esconder Shorts não muda nada: a fileira enche só de vídeos
    auto items=make("VVVSSVVV"); ItemGrid hidden; int sel=0; hidden.build(items,sel,4,true);
    require(hidden.rows.size()==2 && hidden.rows[0].items==std::vector<int>({0,1,2,5}) && hidden.rows[1].items==std::vector<int>({6,7}),"grid: hidden Shorts leave plain rows of videos");
  }
  {  // só Shorts (chip da busca) e prateleiras roláveis da conta seguem como antes
    auto items=make("VSVSV"); ItemGrid only; int sel=0; only.build(items,sel,4,false,0,true);
    require(only.rows.size()==1 && only.rows[0].shorts && only.rows[0].items==std::vector<int>({1,3}),"grid: only-Shorts keeps just the Shorts row");
    std::vector<Video> shelves=make("VVVSVV"); for (auto& v:shelves) v.section="Prateleira";
    ItemGrid carousel; sel=0; carousel.build(shelves,sel,4,false,2);
    require(carousel.rows[0].carousel && carousel.rows[0].items==std::vector<int>({0,1,2}) && carousel.rows[1].shorts && carousel.rows[2].items==std::vector<int>({4,5}),"grid: a scrolling shelf is never held back by the Shorts row");
  }
  {  // Histórico por dia: o Short espera, o título do dia seguinte continua nascendo no seu grupo
    std::vector<Video> day; auto add=[&](const char* id,const char* section,bool shortForm) { Video v; v.id=id; v.section=section; v.shortForm=shortForm; day.push_back(v); };
    add("a","Hoje",false); add("b","Hoje",true); add("c","Hoje",false); add("d","Ontem",true); add("e","Ontem",false);
    ItemGrid grid; int sel=0; grid.build(day,sel,4,false,1);
    int headings=0; for (const auto& row:grid.rows) headings+=!row.heading.empty();
    require(headings==2 && grid.rows[0].heading=="Hoje" && grid.rows[0].items==std::vector<int>({0,2}) && grid.rows[1].shorts && grid.rows[2].heading=="Ontem",
            "grid: history days keep one heading each; the Shorts row closes the first day's row");
  }
  std::cout<<"PASS grid: the Shorts row waits for the row of videos above it to fill\n";
}

// P05: o canal fica acima da 1ª linha do título, com 1 ou 2 linhas (o y antigo era fixo e o título de 2 linhas subia por cima).
static void f86ShortsTextContract() {
  for (float body:{20.f,24.f,29.f,34.f}) for (float chan:{26.f,30.f,36.f}) for (size_t lines:{(size_t)1,(size_t)2}) {
    auto text=shortsTextLayout(lines,body,chan);
    require(text.channelY+chan<=text.titleY,"shorts text: the channel line ends above the first title line");
    require(std::abs(text.titleY+(float)lines*(body+2)-(ui::H-36))<.01f,"shorts text: the title block keeps ending 36 px above the bottom");
    float oldChannelY=(ui::H-36)-chan-54+24;  // a conta anterior: y do fim do laço das linhas, igual para 1 e 2 linhas
    if (lines==2 && body>=24) require(oldChannelY+chan>text.titleY,"shorts text: the old formula overlapped a two-line title (the bug)");
  }
  std::cout<<"PASS shorts text: channel above the title for one and two lines\n";
}

static void f86TextContract() {
  using L=i18n::Lang; using Key=i18n::Key;
  const L langs[]={L::EN,L::PT,L::ES,L::AR};
  for (L l:langs) {
    auto ends=[](const std::string& s,const std::string& tail) { return s.size()>=tail.size() && s.compare(s.size()-tail.size(),tail.size(),tail)==0; };
    const std::string on=i18n::get(l,Key::OnConsole);
    for (Key k:{Key::LocalLater,Key::LocalHistory}) {
      std::string s=i18n::get(l,k);
      require(ends(s,on),"texts: the local lists end with 'On this console' in each language");
      require(s.find("· console")==s.npos && s.find("· consola")==s.npos && s.find("· الجهاز")==s.npos,"texts: no '· console' suffix is left");
    }
    for (Key k:{Key::QuitTitle,Key::AnswerYes,Key::AnswerNo,Key::TryAgain,Key::ListLoadFailed,Key::NoLocalHistory,Key::NoLocalLater}) require(*i18n::get(l,k),"texts: new keys exist in every language");
    require(std::string(i18n::get(l,Key::QuitTitle)).find("Tube360")!=std::string::npos,"texts: the exit question names the app");
    require(std::string(i18n::get(l,Key::AnswerYes))!=i18n::get(l,Key::AnswerNo),"texts: yes differs from no");
    require(std::string(i18n::get(l,Key::ListLoadFailed))!=i18n::get(l,Key::ActionFailed),"texts: a list that did not load no longer says 'could not save'");
    std::set<std::string> messages{i18n::get(l,i18n::playerError("offline")),i18n::get(l,i18n::playerError("gone")),i18n::get(l,i18n::playerError("console")),i18n::get(l,i18n::playerError("clock"))};
    require(messages.size()==4,"texts: offline, unavailable, console and clock failures read differently");
  }
  require(std::string(i18n::get(L::PT,Key::ListLoadFailed))=="Não foi possível carregar. A para tentar de novo.","texts: pt list error is the decided text");
  require(std::string(i18n::get(L::PT,Key::LocalLater))=="Assistir mais tarde · Neste console" && std::string(i18n::get(L::EN,Key::LocalHistory))=="Continue · On this console" &&
          std::string(i18n::get(L::ES,Key::LocalLater))=="Ver más tarde · En esta consola","texts: the local list names");
  require(std::string(i18n::get(L::EN,Key::ActionFailed)).find("save")!=std::string::npos && std::string(i18n::get(L::EN,Key::ListLoadFailed)).find("save")==std::string::npos,"texts: save/load wording");
  // P07: o texto sai do CÓDIGO do erro, nunca do idioma em que alguém o escreveu
  require(i18n::playerError("members")==Key::VideoMembers && i18n::playerError("private")==Key::VideoPrivate && i18n::playerError("age")==Key::VideoAge &&
          i18n::playerError("gone")==Key::VideoGone && i18n::playerError("offline")==Key::NetworkFailed && i18n::playerError("clock")==Key::ClockWrong &&
          i18n::playerError("console")==Key::ConsoleVideoError && i18n::playerError("members_unsupported")==Key::MembersXboxUnavailable,"player error: codes map to their messages");
  require(i18n::playerError("Vídeo privado")==Key::VideoOpenError && i18n::playerError("Vídeo só para membros do canal")==Key::VideoOpenError &&
          i18n::playerError("Vídeo indisponível no YouTube")==Key::VideoOpenError,"player error: Portuguese sentences no longer select the message");
  for (const char* code:{"console","offline","clock","live_waiting","manual_quality_failed","manual_quality_unavailable","something_new"}) require(i18n::playerRetryable(code),"player error: transient failures can be retried");
  for (const char* code:{"members","members_unsupported","private","age","gone"}) require(!i18n::playerRetryable(code),"player error: permanent refusals offer no retry");
  using F=yt::Failure; using P=player::Player;
  require(P::failureKindOf(F::NETWORK,"ERROR")==P::FAIL_OFFLINE && P::failureKindOf(F::DNS,"")==P::FAIL_OFFLINE,"player failure: a network or DNS failure is offline");
  require(P::failureKindOf(F::TLS_DATE,"")==P::FAIL_CLOCK,"player failure: a TLS date failure is the clock");
  require(P::failureKindOf(F::REFUSAL,"ERROR")==P::FAIL_GONE,"player failure: YouTube saying ERROR is an unavailable video");
  require(P::failureKindOf(F::REFUSAL,"LOGIN_REQUIRED")==P::FAIL_CONSOLE && P::failureKindOf(F::HTTP,"ERROR")==P::FAIL_CONSOLE && P::failureKindOf(F::JSON,"")==P::FAIL_CONSOLE,"player failure: other classes keep the console message");
  // P06: o menu do cartão não escreve "· 0:00"
  auto meta=[](const char* channel,int duration) { NavItem item; item.channel=channel; item.duration=duration; return Navigation::menuMeta(item); };
  require(meta("Canal",754)=="Canal · 12:34" && meta("Canal",-1)=="Canal" && meta("Canal",0)=="Canal" && meta("",-1).empty() && meta("",90)=="1:30","card menu: duration only when it is known");
  // lista que não carregou: A tenta de novo só onde isso muda alguma coisa
  NavPage page; page.kind="history"; page.error="x";
  require(Navigation::retryable(page,L::EN),"list error: a history page that failed to load can be retried");
  page.error=i18n::get(L::EN,Key::AccountRequired); require(!Navigation::retryable(page,L::EN),"list error: 'sign in' is not retryable");
  page.error="x"; page.kind="channel"; require(Navigation::retryable(page,L::EN),"list error: a channel page that failed to load can be retried (its text promises A)");
  page.kind="history"; page.error.clear(); require(!Navigation::retryable(page,L::EN),"list error: no error, no retry");
  std::cout<<"PASS texts: local lists, exit question, list error, player error codes, card menu, retry\n";
}

// Revisão, leva 2: o A do rodapé diz o que o A faz; o aviso do "carregar mais" aponta o botão do mapa.
static void f86ReviewContract() {
  using L=i18n::Lang; using Key=i18n::Key;
  auto failed=[](const char* kind) { NavPage p; p.kind=kind; p.loading=false; p.error="x"; return p; };
  require(Navigation::footerA(failed("playlist"),L::EN)==Key::TryAgain,"footer: a playlist that failed to load shows A Try again, not Play all");
  require(Navigation::footerA(failed("channel"),L::EN)==Key::TryAgain,"footer: a channel that failed to load shows A Try again");
  NavPage known=failed("channel"); known.channelId="UC0000000000000000000001"; known.zone=0;
  require(!Navigation::retryOwnsA(known,L::EN) && Navigation::footerA(known,L::EN)==Key::Subscribe,"channel: a failed tab keeps A on the Subscribe button of a known channel");
  known.zone=3; require(Navigation::retryOwnsA(known,L::EN) && Navigation::footerA(known,L::EN)==Key::TryAgain,"channel: away from the Subscribe button, A retries the failed tab");
  require(Navigation::footerA(failed("history"),L::EN)==Key::TryAgain,"footer: a list that failed to load shows A Try again");
  NavPage signedOut=failed("history"); signedOut.error=i18n::get(L::EN,Key::AccountRequired);
  require(Navigation::footerA(signedOut,L::EN)==Key::None,"footer: 'sign in' has no A");
  NavPage emptyLocal; emptyLocal.kind="local_history"; emptyLocal.loading=false;
  require(Navigation::footerA(emptyLocal,L::EN)==Key::None,"footer: an empty local list has no A");
  NavPage ok; ok.kind="playlist"; ok.loading=false; ok.zone=0; NavItem v; v.type="video"; v.id="f86rv000001"; ok.items={v}; ok.grid(4,false);
  require(Navigation::footerA(ok,L::EN)==Key::PlayAll,"footer: a loaded playlist keeps A Play all on its header");
  const ctl::Btn b=ctl::button(ctl::Ctx::Home,ctl::Act::Options);
  const std::string want=b==ctl::Btn::View ? "View" : "Menu", other=b==ctl::Btn::View ? "Menu" : "View";
  for (L l:{L::EN,L::PT,L::ES,L::AR}) {
    const std::string s=pageErrorText(l);
    require(s.find(want)!=s.npos && s.find(other)==s.npos && s.find('{')==s.npos,"page error: the 'load more' notice names the button that opens the page menu");
  }
  ui::buttons360=true;  // Configurações → Ícones dos botões = Xbox 360: a dica desenhada é Back/Start, o aviso tem de dizer o mesmo
  for (L l:{L::EN,L::PT,L::ES,L::AR}) {
    const std::string s=pageErrorText(l);
    require(s.find(b==ctl::Btn::View ? "Back" : "Start")!=s.npos && s.find("View")==s.npos && s.find("Menu")==s.npos,"page error: with the Xbox 360 icons the notice says Back/Start, like the hint");
  }
  ui::buttons360=false;
  std::cout<<"PASS review: footer A follows what A does; the page error names the mapped button\n";
}

static void f86Contracts() { f86GridContract(); f86ShortsTextContract(); f86TextContract(); f86ReviewContract(); }
