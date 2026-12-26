// Contexto das telas: referências ao estado que o run() em main.cpp possui, para que o desenho e a entrada de cada
// tela morem no próprio arquivo (ui_*.hpp) como métodos daqui. Cada tela acrescenta as suas referências na sua seção.
#pragma once
#include <functional>
#include <optional>
#include "remote_control.hpp"
#include "remote_net.hpp"
#include "shorts_feed.hpp"
#include "player_stats.hpp"
#include "ambient_light.hpp"

enum Screen { HOME, SEARCH, PLAYER, SETTINGS, NAV };

// Dados do último erro da Home desenhado, só para o log da captura de teste.
struct ErrorShot { const Feed* feed = nullptr; K title = K::None, help = K::None; };

struct UiContext {
  // ---- compartilhado
  gfx::Gfx& g;
  Settings& settings;
  Input& in;
  Thumbs& thumbs;
  Worker& thumbsWorker;
  MusicNavigation& nav;
  LocalLibraryUI& localUI;
  Account& account;
  uint64_t& frame;
  bool& quit;
  std::string& toast;
  uint64_t& toastUntil;
  bool& railFocus;
  int& railSel;
  float& scroll;
  SleepState& sleep;
  Color& ambient;
  std::function<void()> openSearch;
  std::function<void()> goHome;
  std::function<void()> accountPhoto;
  std::function<void(const std::string&, const std::string&, const std::string&, bool, yt::search::Filters)> openNavFn;
  std::function<void(const Video&, double)> requestVideoFn;
  music::Player& pl;
  Worker& control;
  Video& playing;
  bool& playerFromRemote;
  Screen& screen;
  std::function<void(const Video&, double, bool, std::string)> startVideoFn;
  Worker& navWorker;
  float& railOpen;
  std::shared_ptr<yt::ConsoleAccount>& consoleAccount;
  std::function<void()> stopVideo;
  std::function<void(const std::string&)> openChannelForVideo;
  // ---- Início
  int& zone;
  bool& inResults;
  int& cat;
  std::vector<Shelf>& cats;
  Shelf& results;
  std::string& castWho;
  std::function<void(Shelf&, int, bool, int, bool)> requestFeedFn;
  // ---- Casca: painéis, conta e timer
  int& sleepChoice;
  bool& accountBusy;
  bool& accountKnown;
  bool& accountFailed;
  bool& logoutPanel;
  bool& quitPanel;  // "Sair do Tube360?": o ícone de energia do trilho abre; A sai, B volta (ui_shell.hpp)
  std::function<void()> applySleep;
  std::function<void()> beginLogin;
  std::function<std::string(int)> sleepLabel;
  uint64_t& accountAt;
  bool& phonePanel;
  uint64_t& phonePlaybackSerial;
  std::function<int()> railPage;
  uint64_t& shutdownAt;
  bool& sleepPanel;
  std::string& castCode;
  cast::Status& phoneStatus;
  bool& loginPanel;
  K& loginError;
  std::function<void(const char*)> requestAccount;
  std::function<void(const std::string&)> requestSleep;
  // ---- Busca
  bool& otherKeyboard;  // RB trocou as teclas: em árabe o teclado fica latino, nos outros idiomas fica árabe (i18n::keyboardLanguage)
  textinput::Queue& typing;  // teclado físico (chatpad, USB, PC): o que chegou no quadro; a busca aplica, o main descarta o resto
  std::string& query;
  Screen& searchBack;
  bool& searchMusic;
  SearchUI& searchUI;
  std::function<void(std::string)> doSearch;
  std::function<void()> navBack;
  // ---- Configurações
  sponsorblock::UI& sponsorUI;
  SpeakerPicker& speakerPicker;
  std::function<void()> saveSettings;
  updates::UI& updateUI;
  updates::Service& updater;
  int& settingsRow;
  nest::Config& speakerChoice;
  bool& nestAvailable;
  bool& nestChecked;
  std::string& nestName;
  int& nestOffsetMs;
  bool& nestOut;
  bool& nestSkip;
  std::function<bool()> loadDisplay;
  std::function<void()> rebuildCats;
  // ---- Player
  playback::QualityChoices& offeredQualities;
  playback::QualityChoices& defaultQualities;
  bool& qualityKnown;
  PlayerText& overlayTitle;
  PlayerText& overlayMeta;
  PlayerText& overlayChapter;
  PlayerText& tipLabel;
  PlayerText& tipValue;
  std::string& metaChannel;
  int& clockSecond;
  std::vector<yt::AudioTrack>& audioTracks;
  int& captionIndex;
  std::string& captionInterface;
  std::string& captionVideo;
  std::vector<std::string>& captionLines;
  float (&captionLineWidths)[2];
  cc::Loader& captionLoader;
  cc::Data& captions;
  float& captionWidth;
  int& clockDuration;
  std::string& clockLabel;
  float& clockWidth;
  CommentsUI& commentsUi;
  PlayerExtras& extras;
  const char*& lastMode;
  int& lastOutput;
  int& lastQuality;
  int& lastSourceFps;
  int& lastTargetFps;
  std::string& likeState;
  std::vector<std::string>& manualNoticeLines;
  uint64_t& manualNoticeUntil;
  std::string& metaDate;
  i18n::Lang& metaLang;
  uint64_t& nextAt;
  PlayerUI& playerUI;
  uint64_t& overlayUntil;
  std::vector<std::string>& qualityHelpLines;
  std::string& qualityLabel;
  std::string& resolutionLabel;
  std::string& seekLabel;
  bool& ratePanel;
  int& rateSel;
  playback::SeekHold& seekHold;
  int& seekSecond;
  std::string& selectedAudio;
  std::string& selectedTrackLabel;
  sponsorblock::Playback& sponsors;
  std::vector<std::string>& trackLabels;
  i18n::Lang& trackLang;
  Video& upNext;
  gfx::Video& videoTex;
  uint64_t& nextDeadline;
  bool& endedSent;
  bool& livePaused;
  bool& nextPending;
  std::function<void(const std::string&, const std::string&)> openPlayerChannel;
  std::function<void()> openQuality;
  std::function<void()> resumeLive;
  std::function<void(sponsorblock::Action)> sponsorSeek;
  uint64_t& manualNoticeFont;
  i18n::Lang& manualNoticeLang;
  float& manualNoticeWidth;

  void saveForLater(const NavItem& item, uint64_t now);  // ui_collection.hpp: X = Assistir mais tarde (conta) ou lista local (sem conta)
  uint64_t homeSeenAt = 0;  // ui_home.hpp: última vez que o Início esteve na tela; voltar depois de um tempo atualiza sozinho
  int homeShelves(const Shelf& cur) const;  // ui_home.hpp: 2 = prateleiras do YouTube da conta (Início), 0 = lista única

  void channelSortInput(NavPage& p); // definido em ui_channel.hpp
  void searchChipSelected(NavPage& p); // definido em ui_search.hpp

  std::vector<Video>& related;
  PlayerShelf& shelf;
  std::vector<Video>& shortsQueue;
  shortsfeed::Feed& shortsFeed;
  std::vector<Video>& playedBefore;
  bool& historyBack;
  NavPage& shelfChannel;
  std::string& shortTitle;
  i18n::Lang& shortLang;
  std::vector<std::string>& shortLines;

  bool settingsInside = false;      // Configurações: o foco está dentro da seção (true) ou na coluna de seções (false)
  void refreshPage(uint64_t now, bool quiet = false);   // ui_shell.hpp: o "Atualizar" do Menu (Início e páginas de navegação); quiet: a volta à Home, sem aviso nem mexer no foco
  void openPageMenu();              // Menu sem vídeo em foco: só as opções da página
  void pageMenuIntercept();         // chamado ANTES da cadeia de entrada: o Menu sem vídeo em foco abre o menu da página
  bool videoInFocus() const;        // o mesmo critério com que Início e coleções abrem o menu do vídeo
  bool sleepWarning = false;        // main.cpp copia aqui o aviso do timer de dormir (o Menu não abre por cima dele)

  phonectl::Core& remoteCore;       // pareamento, sessões e fila de ações (remote_control.hpp)
  phonectl::Net& remoteNet;         // a thread do servidor: porta em uso (remote_net.hpp)
  bool remotePanelOpen = false;     // painel com endereço e código; a linha das Configurações abre, A/B fecham
  std::string remoteAddress; uint64_t remoteAddressAt = 0, remoteNoticeUntil = 0;
  uint64_t volumeSaveAt = 0;        // o volume grava o settings.txt 1 s depois do último ajuste (e na saída), não a cada passo
  void remoteDraw(uint64_t now);    // ui_remote.hpp

  bool togglePause();  // ui_player.hpp: A no play, Menu (Start), Shorts e Tocando agora pausam e retomam pela mesma regra

  // Métodos: declarados aqui, definidos no arquivo de cada tela (ui_*.hpp).
  ErrorShot errorShot;
  const char* tr(K key) const { return i18n::get(settings.lang, key); }
  void openNav(const std::string& kind, const std::string& id = "", const std::string& q = "", bool music = false, yt::search::Filters filters = {}) { openNavFn(kind, id, q, music, filters); }
  void startVideo(const Video& v, double t, bool fromRemote, std::string track = {}) { startVideoFn(v, t, fromRemote, std::move(track)); }
  void requestVideo(const Video& v, double t = -1) { requestVideoFn(v, t); }
  void requestFeed(Shelf& shelf, int kind, bool fresh = false, int offset = 0, bool front = false) { requestFeedFn(shelf, kind, fresh, offset, front); }
  // ambiente: brilho grande e suave na cor do vídeo em foco, por cima do fundo e do destaque (assim não há emenda)
  void glow() {
    gfx::rect(g, -160, -220, 860, 600, ui::alpha(ambient, 0.26f), 300, 360);
    gfx::rect(g, 820, 380, 560, 420, ui::alpha(ambient, 0.10f), 210, 300);
  }

  // ---- Casca (ui_shell.hpp)
  void railInput();
  void railDraw(bool remoteOnline);
  void overlaysDraw(uint64_t now, double t, bool sleepWarning, double sleepLeft, const char* storageNotice);
  void sleepWarningInput();
  void sleepPanelInput(uint64_t now);
  void loginInput(uint64_t now);
  void logoutInput();
  void phoneInput();
  void filtersInput();
  void localInput(uint64_t now);
  void videoMenuInput(uint64_t now);
  void speakerPickerInput(uint64_t now);  // ui_settings.hpp: o seletor de caixas, também aberto pelo painel de som
  void unsubscribeInput();
  void quitInput();

  // ---- Busca (ui_search.hpp)
  void searchInput(const char* const* keys);
  void searchTyping();
  void searchDraw(const char* const* keys, double t);

  // ---- Páginas de navegação: entrada genérica em ui_collection.hpp, ganchos por tipo em ui_channel, ui_music e ui_search
  void navInput(uint64_t now);
  void channelHeaderPress(NavPage& p, uint64_t now);
  void channelTabSelected(NavPage& p);
  void playlistHeaderPress(NavPage& p);
  void subscriptionStripInput(NavPage& p, bool left, bool right, bool up, bool down, bool a);
  void musicHomeMove(NavPage& p, bool left, bool right, bool up, bool down);
  void musicTabSelected(NavPage& p);
  void musicPageKeys(NavPage& p, uint64_t now);
  void searchFiltersPress(NavPage& p);

  // ---- Player (ui_player.hpp)
  p123::State p123;                       // C1 C2 C3: capítulos, prévia ao buscar e retomada (player_c123.hpp)
  void p123MediaReady();                  // ui_player_c123.hpp
  void p123Update(uint64_t now);
  bool p123OpenChapters(uint64_t now);
  void p123ChaptersInput(uint64_t now);
  void p123ChaptersDraw(uint64_t now);
  void p123ChapterHint(float x, float y, float limit);
  void p123SeekPreview(float bottom, float barX, float barW);
  void p123RecoveryDraw(uint64_t now, double t);
  void playerPanelInput(uint64_t now);
  void commentsInput(uint64_t now);
  void commentsDraw(uint64_t now);
  void commentsScene(uint64_t now, double t);
  void playerNextInput();
  void ratePanelInput(uint64_t now);
  void playerNoticeDraw(uint64_t now);
  void playerFailedKeys(uint64_t now);  // cartão de falha do vídeo: A tenta de novo, B volta
  bool failureRetryOwnsA() const;     // o A do cartão de falha é do "tentar de novo" (e a dica aparece)
  void playerInput(uint64_t now, int optionCount);
  void playerShelfInput(uint64_t now);
  void playerShelfDraw(uint64_t now);
  std::vector<Video> shelfItems(int tab);
  bool shelfTabShown(int tab);
  int shelfFirstTab();
  void shelfAskChannel();
  void playerWatchLater(uint64_t now);
  bool playerStep(int direction);
  void shortsEnded();
  void adjustVolume(uint64_t now, int direction);
  void soundPanelInput(SoundPanel& p, uint64_t now);
  void soundPanelDraw(const SoundPanel& p, uint64_t now);
  void volumeHud(uint64_t now);
  int shortsIndex() const;
  void shortsStep(int direction);
  void shortsExtend();
  void shortsRequestMore(uint64_t now);  // pede ao worker a próxima leva de Shorts (sequência do YouTube)
  void shortsFeedTick(uint64_t now);    // por quadro, com um Short tocando: repõe a reserva e abandona a espera longa
  void shortsInput(uint64_t now);
  void shortsDraw(uint64_t now, double t);
  void playerUpdate(uint64_t now);
  stats::Sample statsSample();
  void statsDraw();
  void playerDraw(uint64_t now, double t, int optionCount, bool behindLive, bool sleepWarning, double sleepLeft);

  // ---- Música (ui_music.hpp)
  void musicNowInput(uint64_t now);
  void musicNowDraw();
  void musicSleepDraw(double sleepLeft);

  // ---- Configurações (ui_settings.hpp)
  std::optional<int> settingsInput(uint64_t now);
  void settingsDraw();

  // ---- Início (ui_home.hpp)
  void homeInput(uint64_t now);
  void homeDraw(Shelf& cur, double t, double sleepLeft);

  // ---- Miniplayer (main.cpp): o vídeo toca no quadro do canto e `screen` é a tela de navegação por baixo
  bool miniOn = false;

  // ---- Luz ambiente (main.cpp alimenta, ui_player.hpp desenha)
  ambientlight::Light* ambientLight = nullptr;
  void ambientDraw();
  bool ambientActive() const;
};
