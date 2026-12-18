#pragma once
#include "navigation.hpp"
#include "music_queue.hpp"
#include "player_ui.hpp"
#include "audio_tempo.hpp"
#include "yt/app/lyrics.hpp"

struct MusicNavigation : Navigation {
  bool localQueue = false;
  size_t queueIndex = 0;
  std::string queueStart;
  bool nativePage() const { return !pages.empty() && pages.back().native; }

  // Tocando agora. Zonas do foco: botões, barra de tempo, lista da fila, abas da direita, seletor Música/Vídeo.
  enum Zone { ZoneButtons, ZoneSeek, ZoneQueue, ZoneTabs, ZoneMode };
  enum Button { BtnPrev, BtnBack10, BtnPlay, BtnForward30, BtnNext, BtnLike, BtnDislike, BtnRepeat, BtnShuffle, BtnSound, BtnSpeed, BtnCount };
  SoundPanel sound;                             // painel do botão de som (TV ou caixa e volume), o mesmo do player
  bool speedOpen = false; int speedSel = audio::musicSpeedNormal; double speed = 1;  // painel de velocidade (0,5x a 3x) e a velocidade que toca, copiada do player a cada quadro
  std::string queueKind; bool podcast = false;  // de onde veio a fila ("album", "playlist", "radio"...) e se são episódios de podcast: sem crossfade, sem rádio no fim, retoma onde parou
  int queueSel = 0, queueTop = 0, tab = 0;      // tab: 0 = A seguir, 1 = Letra, 2 = Relacionados
  int relatedSel = 0, relatedTop = 0, rowsTab = -1;
  bool railHasFocus = false;                    // o foco está no trilho lateral: a moldura da lista não aparece
  bool lyricsFailed = false, autoplay = true, autoFocus = false, continuing = false, relatedLoaded = false;  // autoplay: ao fim da fila, segue com a rádio
  std::vector<NavItem> related; std::string relatedId;
  std::string radioFor;                         // faixa da qual a rádio de continuação ainda tem de ser pedida (o worker pode estar ocupado)
  std::string queueTitle;                       // de onde veio a fila ("Rádio · música", nome da playlist), mostrado sobre a lista
  int repeat = musicqueue::OFF;
  bool shuffled = false, moving = false, videoMode = false;
  bool seekPending = false; double seekTarget = 0; uint64_t seekAt = 0;
  std::vector<NavItem> queueSaved;              // ordem antes do aleatório
  std::string rating;                           // LIKE, DISLIKE ou vazio, copiado do `likeState` do main a cada quadro
  std::vector<std::string> lyricWrap; std::string lyricWrapSig;  // letra quebrada na largura da coluna
  // Letra sincronizada (issue #80): a letra com tempo, cada verso já quebrado na coluna, a rolagem e a linha cantada. Nada disto é
  // refeito por quadro: o desenho só percorre os versos visíveis; quebra e alturas mudam com a linha cantada ou com o layout.
  lyrics::Track lyricTrack; lyrics::Flow lyricFlow;
  std::vector<std::vector<std::string>> lyricRows; std::vector<uint8_t> lyricRowCount;
  std::vector<std::string> lyricActiveRows; std::string lyricRowsSig, lyricSourceShown;
  int lyricActive = -2; bool lyricsAsked = false;  // lyricsAsked: o pedido em curso foi feito com a opção ligada
  static std::string lyricsPath(const std::string& id, i18n::Lang lang, bool synced) {
    return "/api/nav/lyrics?id=" + id + "&lang=" + i18n::code(lang) + (synced ? "&synced=1" : "");
  }
  void clearLyricTrack() { lyricTrack.clear(); lyricRows.clear(); lyricRowCount.clear(); lyricActiveRows.clear(); lyricRowsSig.clear(); lyricSourceShown.clear(); lyricActive = -2; lyricFlow = {}; }
  std::vector<std::string> rowTitle, rowArtist; // textos já cortados da janela da fila
  int rowsFor = -1; float rowsWidth = 0; uint64_t rowsRev = 0, queueRev = 1;
  float builtWidth = -1; bool builtLarge = false;  // layout para o qual título e artista foram cortados

  void clearLocalQueue() { localQueue = false; podcast = false; queueKind.clear(); ownsQueue = false; queue.clear(); queueStart.clear(); queueTitle.clear(); radioFor.clear(); continuing = false; resetNow(); }
  void resetNow() {
    queueSel = queueTop = tab = relatedSel = relatedTop = 0; autoFocus = false; related.clear(); relatedId.clear(); relatedLoaded = false; lyricsFailed = false; repeat = musicqueue::OFF; shuffled = moving = videoMode = seekPending = false;
    queueSaved.clear(); nowZone = 0; nowSel = BtnPlay; ++queueRev; lyricWrap.clear(); lyricWrapSig.clear(); clearLyricTrack();
  }
  void queueChanged() { ++queueRev; }
  // Reordenar à mão desfaz o "voltar à ordem original" do aleatório (a ordem original já não vale).
  void saveOrderBroken() { queueSaved.clear(); shuffled = false; }
  bool advance(size_t& to) const { return localQueue && musicqueue::advance(queueIndex, queue.size(), repeat, to); }
  bool skipNext(size_t& to) const { return localQueue && musicqueue::next(queueIndex, queue.size(), repeat, to); }
  bool skipPrevious(double position, size_t& to) const { return localQueue && musicqueue::previous(queueIndex, queue.size(), repeat, position, to); }
  void toggleShuffle(uint32_t seed) {
    if (!localQueue || queue.size() < 3) return;
    if (shuffled) { musicqueue::unshuffle(queue, queueSaved, queueIndex); shuffled = false; }
    else { musicqueue::shuffle(queue, queueSaved, queueIndex, seed); shuffled = true; }
    queueSel = (int)queueIndex; queueChanged();
  }
  void prepareNow(gfx::Gfx& g, Video& playing, i18n::Lang lang);
  void drawNow(gfx::Gfx& g, Thumbs& thumbs, Worker& worker, const Video& playing, double pos, double duration, bool paused, bool waiting, K error, uint64_t frame, i18n::Lang lang);
};
