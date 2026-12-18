#pragma once
#include "player.hpp"
#include "yt/catalog_replay.hpp"
#include <mutex>

namespace music {
// Qualidade do áudio: a escada de formatos AAC que o cliente devolveu (139 baixa, 140 normal, 141 alta) na faixa de idioma escolhida.
inline const yt::AudioTrack* ladderEntry(const yt::Video& m, int itag) {
  for (const auto& t : m.audioLadder) if (t.format.itag == itag && (m.selectedAudio.empty() || t.code == m.selectedAudio) && !t.format.url.empty()) return &t;
  return nullptr;
}
inline bool lowOffered(const yt::Video& m) { return ladderEntry(m,139) != nullptr; }
inline bool highOffered(const yt::Video& m) { return ladderEntry(m,141) != nullptr; }
// 0 Automática (a escolha de sempre do core), 1 Baixa (139), 2 Alta (141). Sem o formato pedido fica a Automática. Devolve o itag que vale.
inline int chooseQuality(yt::Video& m, int quality) {
  if (quality == 1) if (auto* t = ladderEntry(m,139)) { m.audio = t->format; return 139; }
  if (quality == 2) if (auto* t = ladderEntry(m,141)) { m.audio = t->format; return 141; }
  return m.audio.itag;
}
// O adaptador mantém a negociação VISIONOS e deixa o seletor existente escolher AAC adaptativo.
class AudioTransport final : public yt::Transport {
  yt::Transport& source;
public:
  explicit AudioTransport(yt::Transport& net) : source(net) {}
  yt::Response request(const std::string& url, const std::string& body = {}, bool form = false) override {
    yt::Request q; q.url = url; q.body = body; q.form = form; return send(q);
  }
  static std::string audioResponse(std::string body) {
    yt::catalog::J data;
    if (yt::catalog::parse(body,data)) {
      auto root = data.get<yt::catalog::Object>();
      const auto& streams = yt::catalog::get(data,"streamingData");
      if (streams.is<yt::catalog::Object>()) {
        auto sd = streams.get<yt::catalog::Object>(); sd.erase("formats");
        root["streamingData"] = yt::catalog::J(sd); body = yt::catalog::J(root).serialize();
      }
    }
    return body;
  }
  yt::Response send(const yt::Request& q) override {
    auto r = source.send(q);
    if (q.url.find("/youtubei/v1/player?") == std::string::npos || r.status != 200) return r;
    r.body = audioResponse(std::move(r.body));
    return r;
  }
};

struct Player : player::Player {
  bool audioOnly = false, playingAudio = false;
  uint64_t drainAt = 0;
  // ---- Gapless e crossfade (0.4.5 M). A decodificação continua na faixa seguinte da fila no MESMO fluxo de áudio, sem reabrir: a troca
  // não tem silêncio. `next` é o que vem depois (a tela da fila avisa); a faixa seguinte é preparada (media + primeiro pedaço do arquivo)
  // por uma thread própria enquanto a atual toca, e quando a posição cruza o ponto da troca `crossed` pede à tela que adote a faixa.
  struct Next { std::string id; bool prefetch = true; bool fade = true; };
  std::atomic<double> crossfade{0};      // segundos de transição, 0 = só gapless
  std::atomic<int> audioQuality{0};      // 0 Automática, 1 Baixa, 2 Alta
  std::atomic<bool> highSeen{false}, lowSeen{false};  // algum áudio já trouxe 141 / 139 (a opção Alta só aparece quando sim)
  std::atomic<int> audioItag{0};         // itag em uso na faixa atual
  std::atomic<double> mediaDuration{0};  // duração que o YouTube informou: episódio de podcast chega da lista sem duração
  std::mutex nextMu; Next next;
  // A preparação tem a bandeira de cancelamento PRÓPRIA (`stop`): o arquivo preparado vira o arquivo que toca e leva a bandeira junto. Cancelar a
  // preparação seguinte (a fila mudou) nunca mexe na faixa que está tocando.
  using Flag = std::shared_ptr<std::atomic_bool>;
  struct Prepared { std::string id; yt::Video media; std::unique_ptr<yt::RangeFile> file; std::unique_ptr<h264::Stream> stream; Flag stop; };
  struct PrepJob { Player* self; std::string id, language; int quality, mode; uint64_t gen; Flag stop, done; SDL_Thread* thread = nullptr; };
  std::mutex prepMu; Prepared prep; std::atomic<int> prepState{0};  // 0 nada, 1 preparando, 2 pronta, 3 falhou (para prep.id)
  Flag prepRun; uint64_t prepGen = 0;                                // (sob prepMu) bandeira do preparo em curso ou pronto, e a geração que vale
  std::vector<std::unique_ptr<PrepJob>> prepJobs;                    // só a thread da tela: preparos em curso ou cancelados que ainda não foram recolhidos
  SDL_AtomicInt prepBytes{};
  std::atomic<int> handover{0};          // 1: a decodificação já entrega a faixa seguinte; vale a partir de `handoverAt` (linha do tempo)
  std::atomic<double> handoverAt{0}, handoverEnd{0};   // onde a seguinte entra na linha do tempo / onde a anterior de fato acaba (com crossfade vem depois)
  std::atomic<int> deferredFailure{0};   // a seguinte (já anunciada) falhou depois de a atual ficar inteira na fila: a falha só aparece quando a fila esvazia
  std::atomic<bool> crossed{false};      // a posição passou do ponto da troca: a tela chama start() com a faixa seguinte e ele a adota
  std::mutex crossMu; std::string crossedId; yt::Video crossedMedia;
  // O arquivo que a decodificação lê agora. Um arquivo preparado pela outra thread tem o cancelamento dela, não o `stop` deste player:
  // o halt cancela as conexões dele por aqui, senão esperaria a rede.
  std::mutex fileMu; yt::RangeFile* activeFile = nullptr;
  void registerFile(yt::RangeFile* f) { std::lock_guard<std::mutex> l(fileMu); activeFile = f; }
  void cancelFiles() { std::lock_guard<std::mutex> l(fileMu); if (activeFile) for (int i = 0; i < activeFile->laneCount; ++i) activeFile->lanes[i].net->cancel(); }
  struct ActiveGuard { Player& p; ~ActiveGuard() { p.registerFile(nullptr); } };
  ~Player() { halt(); stopPrepare(); reapPrepare(true); }
  void setNext(const Next& n) {
    std::lock_guard<std::mutex> l(nextMu);
    next = n;
  }
  Next nextTrack() { std::lock_guard<std::mutex> l(nextMu); return next; }

  double stuckQueued = -1; uint64_t stuckAt = 0;   // resto da fila de áudio que não anda depois do fim do arquivo
  std::atomic<bool> audioDone{false};
  std::atomic<int> audioFailure{0};
  std::atomic<double> audioTail{0};

  void start(const std::string& video, double at, const std::string& name, double length,
             int height, bool speaker, bool renewing = false, int mode = -1, const std::string& track = {}, bool members = false) {
    const bool requested = speaker;
    if (audioOnly && adopt(video,at,name,length)) return;   // a decodificação já está nela: só troca o nome da faixa
    speaker = resolveSpeaker(requested && speed == 1);   // com velocidade escolhida o som fica na TV (o Nest não acompanha o esticador)
    // sem Nest configurado a música toca na TV (speakerMissing avisa quem chamou)
    halt(!speaker);
    memberVideo = members || (video == id && memberVideo);
    playingAudio = audioOnly;
    if (!playingAudio) { player::Player::start(video,at,name,length,height,requested,renewing,mode,track,members); return; }
    if (mode >= 0) videoMode = mode;
    if (!track.empty()) audioSelection = track; else if (video != id) audioSelection = "original";
    audioTracks.clear(); selectedAudio.clear(); tracksReady = false; adapted = false;
    presentFps = playback::rate(videoMode); actualFps = 0;
    id = video; startAt = std::max(0.0,at); lastPos = startAt; title = name; duration = length; quality = height;
    stop = false; paused = false; live = false; state = player::CONNECTING;
    speakerRequested = speaker; nest = false; nestFailed = false; renew = consoleFailure = mediaReady = false;
    castMediaReady = false; decEnded = false;
    validUntil = 0; cachedQuality = 0;
    actualHeight = 0; error.clear(); audioDone = false; audioFailure = 0; audioTail = 0; hasAudio = false; drainAt = 0; stuckQueued = -1; stuckAt = 0;
    firstPts = -1; wallStart = pausedAt = pausedTotal = 0; refill = reservePaused = false; deviceDrained();
    openedMs = SDL_GetTicks(); droppedFrames = shownFrames = 0;
    output = speaker || !directSpeaker.sample().quiet ? CAST : LOCAL;
    readyMs = tuneAt = 0; screenSec = -1; tickMs = 0; tracking = false;
    masterMs = speakerTargetMs = trimMs = cueMs = -1;
    armed = mutedForCast = localPlaying = pictureReady = false; mutedAt = 0;
    speakerPause = nestCmd = 0;
    SDL_LockMutex(nmu); nestState = 0; nestPos = nestStampMs = 0; SDL_UnlockMutex(nmu);
    SDL_SetAtomicInt(&audioBaseMs,-1); SDL_SetAtomicInt(&pushed,0); SDL_SetAtomicInt(&netBytes,0);
    liveRate = 1; liveClockOffset = 0;   // o alcance de uma live anterior não pode acelerar a posição e a letra da música
    if (audio) { SDL_PauseAudioStreamDevice(audio); SDL_ClearAudioStream(audio); SDL_SetAudioStreamFrequencyRatio(audio,1); }
    tempo.reset(speed); handover = 0; crossed = false; deferredFailure = 0; mediaDuration = 0;
    tvSound(false);
    decThread = yt::worker([](void* p) {
      static_cast<Player*>(p)->decodeAudio();
      return 0;
    },"music-aac",this);
    if (!decThread) { error = "console"; state = player::FAILED; }
    nestThread = yt::worker(nestMain,"music-nest",this);
  }
  // ---- Preparo da faixa seguinte -------------------------------------------------------------------------------------
  // Cancelar não espera a thread (a thread da tela não pode parar na rede): a geração faz o preparo cancelado descartar o que trouxer.
  void stopPrepare() {
    { std::lock_guard<std::mutex> l(prepMu);
      if (prepRun) *prepRun = true;
      prepRun.reset(); prep = {}; prepState = 0; ++prepGen; }
    reapPrepare(false);
  }
  // Recolhe as threads de preparo que já acabaram (`all`: espera todas, no destruidor).
  void reapPrepare(bool all) {
    for (auto it = prepJobs.begin(); it != prepJobs.end();) {
      if (all || (*it)->done->load()) { SDL_WaitThread((*it)->thread,nullptr); it = prepJobs.erase(it); } else ++it;
    }
  }
  static int prepareMain(void* p) { auto* job = static_cast<PrepJob*>(p); job->self->prepareRun(*job); *job->done = true; return 0; }
  void prepareRun(PrepJob& job) {
    auto net = yt::catalog::transport(job.stop.get());
    AudioTransport audioNet(*net); yt::Client client(audioNet,cacheBase);
    client.setLanguage(job.language);
    yt::Video m = client.player(job.id,job.quality,nullptr,job.mode,"original",{},stableOn);
    auto fail = [&](const char* why) {
      LOG("musica: faixa seguinte %s nao ficou pronta (%s)",job.id.c_str(),why);
      std::lock_guard<std::mutex> l(prepMu); if (job.gen == prepGen) prepState = 3;
    };
    if (*job.stop) return;
    if (m.status != "OK" || m.audio.url.empty()) { fail("resposta"); return; }
    if (highOffered(m)) highSeen = true;
    if (lowOffered(m)) lowSeen = true;
    chooseQuality(m,audioQuality);
    auto file = std::make_unique<yt::RangeFile>(yt::catalog::transport(job.stop.get()),m.audio.url,&prepBytes);
    auto stream = std::make_unique<h264::Stream>();
    int r = stream->open(file.get(),yt::RangeFile::pull,1,true,false,yt::RangeFile::seek);
    if (*job.stop) return;
    if (r < 0) { fail("abrir"); return; }
    std::lock_guard<std::mutex> l(prepMu);
    if (job.gen != prepGen) return;
    prep.media = std::move(m); prep.file = std::move(file); prep.stream = std::move(stream); prep.stop = job.stop; prepState = 2;
    LOG("musica: faixa seguinte %s pronta (itag %d)",job.id.c_str(),prep.media.audio.itag);
  }
  // Chamada a cada quadro pela tela: começa a preparar a faixa seguinte quando faltam `prepareLeadSec` para a atual acabar.
  // Uma preparação por id: a que falhou ou foi consumida não recomeça até a faixa seguinte mudar.
  static constexpr double prepareLeadSec = 50;
  std::string prepFor;   // só a thread da tela lê e escreve
  void maybePrepare() {
    const Next n = nextTrack();
    if (n.id.empty() || !n.prefetch || speakerRequested || id == n.id) { if (prepState != 0 && prepState != 1) stopPrepare(); prepFor.clear(); return; }
    if (prepFor != n.id) { if (prepState != 0) stopPrepare(); prepFor.clear(); }
    if (prepFor == n.id || state != player::PLAYING || duration <= 0 || duration - lastPos > prepareLeadSec) return;
    reapPrepare(false);
    auto job = std::make_unique<PrepJob>(PrepJob{this,n.id,requestLanguage,quality,videoMode,0,std::make_shared<std::atomic_bool>(false),std::make_shared<std::atomic_bool>(false)});
    { std::lock_guard<std::mutex> l(prepMu); prep = {}; prep.id = n.id; prepState = 1; job->gen = ++prepGen; prepRun = job->stop; }
    prepFor = n.id;
    job->thread = yt::worker(prepareMain,"music-pre",job.get());
    if (!job->thread) { std::lock_guard<std::mutex> l(prepMu); prepState = 3; return; }
    prepJobs.push_back(std::move(job));
  }
  // Entrega a faixa preparada para `want` (espera até `waitMs` se ainda estiver sendo preparada).
  bool takePrepared(const std::string& want, yt::Video& m, std::unique_ptr<yt::RangeFile>& f, std::unique_ptr<h264::Stream>& s, Flag& flag, uint64_t waitMs) {
    const uint64_t until = SDL_GetTicks() + waitMs;
    for (;;) {
      {
        std::lock_guard<std::mutex> l(prepMu);
        if (prep.id != want) return false;
        if (prepState == 2) { m = std::move(prep.media); f = std::move(prep.file); s = std::move(prep.stream); flag = std::move(prep.stop); prep = {}; prepRun.reset(); prepState = 0; return true; }
        if (prepState != 1) return false;
      }
      if (stop || SDL_GetTicks() >= until) return false;
      SDL_Delay(15);
    }
  }
  std::string joinId() { std::lock_guard<std::mutex> l(crossMu); return crossedId; }
  // A decodificação já entrou na seguinte, mas a tela desistiu dela: a faixa termina na emenda e o que foi decodificado da seguinte não toca.
  void endAtJoin() {
    LOG("musica: a tela desistiu da faixa seguinte, termina na emenda (%.2f s)",handoverEnd.load());
    handover = 0; crossed = false;
    { std::lock_guard<std::mutex> l(crossMu); crossedId.clear(); }
    if (audio) SDL_PauseAudioStreamDevice(audio);
    lastPos = startAt+handoverEnd.load(); state = player::ENDED;
  }
  // A decodificação já está na faixa `video` (a posição cruzou o ponto da troca): só passa os dados dela para o estado público.
  bool adopt(const std::string& video, double at, const std::string& name, double length) {
    if (!playingAudio || !crossed.load() || at > .5) return false;
    std::lock_guard<std::mutex> l(crossMu);
    if (crossedId != video) return false;
    id = video; title = name; duration = length > 0 ? length : double(crossedMedia.duration);
    startAt = -handoverAt.load(); lastPos = 0; error.clear();   // lastPos = startAt + posição da linha do tempo = tempo dentro da faixa nova
    media = std::move(crossedMedia); audioTracks = media.audioTracks; selectedAudio = media.selectedAudio; tracksReady = true;
    audioItag = media.audio.itag; mediaReady = true; mediaDuration = media.duration;
    useLoudness(media.hasLoudness, media.loudnessDb, media.loudnessSource.c_str(), false);   // volume estável da faixa que entrou, em rampa
    handover = 0; crossed = false; crossedId.clear();
    LOG("musica: troca sem pausa para %s (itag %d)",id.c_str(),audioItag.load());
    return true;
  }

  // ---- Decodificação ----------------------------------------------------------------------------------------------------
  // Uma faixa em leitura. `origin` é o instante da faixa que vira `offset` na linha do tempo do fluxo (a primeira faixa começa em
  // `startAt`; a seguinte entra em `offset`, onde a anterior acaba ou começa a se fundir).
  struct Run {
    double offset = 0, origin = 0, holdFrom = -1, duration = 0;
    bool following = false, announced = false, resume = false;   // resume: continua a mesma faixa depois de a URL vencer (403)
    std::vector<float>* hold = nullptr;          // PCM retido do fim desta faixa (crossfade) a partir de `holdFrom`
    const std::vector<float>* mixIn = nullptr;   // PCM retido do fim da faixa anterior, que se funde com o começo desta
    size_t mixed = 0;
    int itag = 0;
    uint64_t decoded = 0, work = 0, frames = 0;
  };
  // Quanto PCM à frente do relógio o decodificador guarda. Com a faixa seguinte a caminho guarda mais, para a troca ter folga.
  double lookahead() {
    const Next n = nextTrack();
    if (n.id.empty() || !n.prefetch || speakerRequested) return 2.0;
    return 3.0 + crossfade.load()*.5;
  }
  bool put(const float* pcm, int count, double t) {
    for (int done = 0; done < count;) {
      int n = std::min(4096,count-done);
      if (!putAudio(pcm+2*done,n,t+done/44100.0)) return false;
      done += n;
    }
    return true;
  }
  bool emit(Run& r, float* pcm, int count, double t) {
    if (count <= 0) return true;
    if (r.following && !r.announced) { r.announced = true; handover = 1; }   // o primeiro PCM da faixa seguinte já está a caminho do SDL
    if (r.mixIn) {
      const size_t total = r.mixIn->size()/2;
      const int n = int(std::min<size_t>(size_t(count),total > r.mixed ? total-r.mixed : 0));
      for (int i = 0; i < n; ++i) {
        const float x = (float(r.mixed+size_t(i))+.5f)/float(total), ga = std::cos(x*1.5707963f), gb = std::sin(x*1.5707963f);
        for (int c = 0; c < 2; ++c) pcm[2*i+c] = (*r.mixIn)[2*(r.mixed+size_t(i))+size_t(c)]*ga + pcm[2*i+c]*gb;
      }
      r.mixed += size_t(n);
      if (r.mixed >= total) r.mixIn = nullptr;
    }
    if (r.hold && r.holdFrom >= 0) {
      int keep = count;
      if (t >= r.holdFrom) keep = 0;
      else if (t+count/44100.0 > r.holdFrom) keep = int(std::ceil((r.holdFrom-t)*44100));
      keep = std::clamp(keep,0,count);
      if (keep && !put(pcm,keep,t)) return false;
      if (keep < count) r.hold->insert(r.hold->end(),pcm+2*keep,pcm+2*count);
      return true;
    }
    return put(pcm,count,t);
  }
  int pump(h264::Stream& stream, Run& r) {
    uint64_t since = SDL_GetTicks();
    auto receive = [&](AVPacket* packet) {
      uint64_t begin = SDL_GetTicksNS();
      int rc = avcodec_send_packet(stream.audio,packet);
      if (rc < 0) return rc;
      while (!stop) {
        rc = avcodec_receive_frame(stream.audio,stream.frame);
        if (rc == AVERROR(EAGAIN) || rc == AVERROR_EOF) break;
        if (rc < 0) return rc;
        double local = stream.pts(stream.ai);
        int count = stream.convert(stream.frame);
        if (!std::isfinite(local) || count < 0 || stream.frame->decode_error_flags) return AVERROR_INVALIDDATA;
        double t = local-r.origin+r.offset;
        // A retomada após URL vencida descarta apenas o pré-roll já entregue ao SDL; a faixa seguinte só descarta o pré-roll negativo.
        const double floor = r.following && !r.resume ? r.offset : audioTail.load();
        int skip = int(std::min<double>(count,std::max(0.0,std::ceil((floor-t)*44100))));
        if (skip < count) {
          if (skip) std::memmove(stream.pcm.data(),stream.pcm.data()+2*skip,size_t(count-skip)*2*sizeof(float));
          t += skip/44100.0; count -= skip;
          if (!emit(r,stream.pcm.data(),count,t)) return AVERROR_INVALIDDATA;
          audioTail = t + count/44100.0; r.frames += uint64_t(count);
        }
        ++r.decoded;
        r.work += SDL_GetTicksNS()-begin;
        while (!stop && audioQueuedSec() > lookahead()) { trimReserve(); SDL_Delay(8); }
        begin = SDL_GetTicksNS();
      }
      return rc == AVERROR(EAGAIN) || rc == AVERROR_EOF ? 0 : rc;
    };
    int result = 0;
    while (result >= 0 && !stop) {
      result = av_read_frame(stream.fmt,stream.pkt);
      if (result == AVERROR_EOF && (!stream.io->error || stream.io->error == AVERROR_EOF)) {
        result = receive(nullptr);
        if (result >= 0) {
          double t = audioTail.load(); int count = stream.convert(nullptr);
          if (count < 0 || !emit(r,stream.pcm.data(),count,t)) result = AVERROR_INVALIDDATA;
          else audioTail = t+count/44100.0;
        }
        break;
      }
      if (result < 0) break;
      if (stream.pkt->stream_index == stream.ai) result = receive(stream.pkt);
      av_packet_unref(stream.pkt);
      if (SDL_GetTicks()-since >= 5000) {
        LOG("musica: AAC itag %d, video 0 quadros, CPU %.2f ms/AAC, PCM %.0f ms",r.itag,r.decoded ? r.work/1e6/r.decoded : 0,audioQueuedSec()*1000);
        since = SDL_GetTicks();
      }
    }
    const double end = audioTail.load()-r.offset+r.origin;   // onde a faixa terminou, no tempo dela
    if (result >= 0 && r.duration > 0 && end+1.25 < r.duration) result = AVERROR_INVALIDDATA;
    return result;
  }
  // Quanto do fim da faixa fica retido para o crossfade (0 = nada): só com a seguinte a caminho e sem Nest.
  double fadeSeconds(const Run& r) {
    const Next n = nextTrack();
    const double x = crossfade.load();
    if (x <= 0 || n.id.empty() || !n.prefetch || !n.fade || speakerRequested || r.duration < 3*x) return 0;
    return x;
  }
  void decodeAudio() {
    player::moveToHardwareThread(2);
    auto net = yt::catalog::transport(&stop);
    AudioTransport audioNet(*net); yt::Client client(audioNet,cacheBase);
    uint64_t decoded = 0;
    int result = 0;
    std::vector<float> held, mixSrc;   // fim retido desta faixa / da anterior (crossfade)
    Run run;
    Flag fileStop;   // bandeira de cancelamento do arquivo que toca, quando ele veio da preparação (declarada antes do arquivo: morre depois dele)
    std::unique_ptr<yt::RangeFile> file; std::unique_ptr<h264::Stream> stream;
    int deferred = 0;
    ActiveGuard active{*this};   // declarado depois de `file`: desregistra antes de o arquivo ser destruído
    std::string trackId = id;
    for (int attempt = 0; attempt < 2 && !stop; ++attempt) {
      client.setLanguage(requestLanguage);
      registerFile(nullptr); file.reset(); stream.reset();
      // Faixa já preparada (a pessoa pulou para ela): evita a ida à rede
      const bool reused = !attempt && audioSelection == "original" && takePrepared(id,media,file,stream,fileStop,2500);
      if (!reused) {
        media = client.player(id,quality,nullptr,videoMode,audioSelection,AudioTransport::audioResponse(memberResponse(&client)),stableOn);
        if (stop) return;
        if (media.status != "OK" || media.audio.url.empty()) {
          if (media.reason == "members" || media.reason == "private" || media.reason == "age") error = media.reason;
          audioFailure = AVERROR_STREAM_NOT_FOUND; return;
        }
        if (highOffered(media)) highSeen = true;
        if (lowOffered(media)) lowSeen = true;
        chooseQuality(media,audioQuality);
      }
      audioItag = media.audio.itag; mediaDuration = media.duration;
      if (!attempt) { audioTracks = media.audioTracks; selectedAudio = media.selectedAudio; tracksReady = true; }
      mediaReady = true; castMediaReady = true;
      useLoudness(media.hasLoudness, media.loudnessDb, media.loudnessSource.c_str(), attempt == 0);
      if (!reused) {
        file = std::make_unique<yt::RangeFile>(yt::catalog::transport(&stop),media.audio.url,&netBytes);
        stream = std::make_unique<h264::Stream>();
        result = audio ? stream->open(file.get(),yt::RangeFile::pull,1,true,false,yt::RangeFile::seek) : AVERROR(ENODEV);
      } else result = 0;
      registerFile(file.get());
      if (result >= 0) result = stream->seekTime(startAt + audioTail.load());
      if (result >= 0) { hasAudio = true; state = player::BUFFERING; }
      run = Run{}; run.origin = startAt; run.itag = media.audio.itag; run.duration = media.duration;
      if (const double x = fadeSeconds(run)) { run.hold = &held; run.holdFrom = media.duration-x-startAt; }
      if (result >= 0) result = pump(*stream,run);
      decoded += run.decoded;
      if (file->status != 403 || attempt) break;
    }
    if (stop) return;
    // Uma faixa que acabou bem e tem outra atrás dela segue no mesmo fluxo; se a seguinte não abrir, esta termina como sempre.
    while (!stop && result >= 0) {
      const Next n = nextTrack();
      if (n.id.empty() || !n.prefetch || speakerRequested || n.id == trackId) break;
      Flag nextStop; yt::Video nm; std::unique_ptr<yt::RangeFile> nf; std::unique_ptr<h264::Stream> ns;
      if (!takePrepared(n.id,nm,nf,ns,nextStop,3500)) {
        // A preparação não veio (faixa curta demais, falhou): tenta abrir aqui, ainda dentro da folga do PCM já na fila
        nm = client.player(n.id,quality,nullptr,videoMode,"original",{},stableOn);
        if (stop) return;
        if (nm.status != "OK" || nm.audio.url.empty()) break;
        chooseQuality(nm,audioQuality);
        nf = std::make_unique<yt::RangeFile>(yt::catalog::transport(&stop),nm.audio.url,&netBytes);
        ns = std::make_unique<h264::Stream>();
        if (ns->open(nf.get(),yt::RangeFile::pull,1,true,false,yt::RangeFile::seek) < 0) break;
      }
      if (highOffered(nm)) highSeen = true;
      const double tend = audioTail.load();
      const double begin = tend-double(held.size()/2)/44100.0;   // com crossfade a seguinte entra onde o fim retido começa
      mixSrc = std::move(held); held.clear();
      Run follow; follow.following = true; follow.offset = begin; follow.origin = 0; follow.itag = nm.audio.itag; follow.duration = nm.duration;
      follow.mixIn = mixSrc.empty() ? nullptr : &mixSrc;
      if (const double x = fadeSeconds(follow)) { follow.hold = &held; follow.holdFrom = begin+nm.duration-x; }
      { std::lock_guard<std::mutex> l(crossMu); crossedMedia = nm; crossedId = n.id; }
      handoverAt = begin; handoverEnd = tend;
      LOG("musica: %s segue %s sem pausa (troca em %.2f s%s)",trackId.c_str(),n.id.c_str(),begin,mixSrc.empty() ? "" : ", com crossfade");
      registerFile(nf.get());
      result = pump(*ns,follow);
      decoded += follow.decoded;
      // URL vencida no meio da faixa adotada sem pausa: pede de novo e continua de onde parou, como a primeira faixa faz
      if (result < 0 && !stop && follow.announced && nf->status == 403) {
        LOG("musica: %s: URL vencida no meio da faixa, renovando",n.id.c_str());
        yt::Video renewed = client.player(n.id,quality,nullptr,videoMode,"original",{},stableOn);
        if (!stop && renewed.status == "OK" && !renewed.audio.url.empty()) {
          chooseQuality(renewed,audioQuality);
          registerFile(nullptr); ns.reset();
          nf = std::make_unique<yt::RangeFile>(yt::catalog::transport(&stop),renewed.audio.url,&netBytes);
          ns = std::make_unique<h264::Stream>();
          registerFile(nf.get());
          int r = ns->open(nf.get(),yt::RangeFile::pull,1,true,false,yt::RangeFile::seek);
          if (r >= 0) r = ns->seekTime(audioTail.load()-follow.offset);
          if (r >= 0) { follow.resume = true; result = pump(*ns,follow); decoded += follow.decoded; } else result = r;
        }
      }
      run = follow;
      if (stop) return;
      if (result < 0) LOG("musica: a seguinte %s falhou %s de soar (resultado %d, HTTP %ld)",n.id.c_str(),follow.announced ? "depois" : "antes",result,nf->status);
      if (result < 0 && !follow.announced) { result = 0; break; }   // a seguinte não abriu: esta faixa acabou como sempre e a tela a reabre
      if (result < 0) { deferred = result; result = 0; break; }      // a seguinte já tem som na fila e falhou depois: a atual fica inteira, a falha é da seguinte
      trackId = n.id; stream = std::move(ns); file = std::move(nf); fileStop = std::move(nextStop);
      // a próxima volta do laço lê `nextTrack()` de novo: a tela já avisou quem vem depois da que acabou de entrar
    }
    if (stop) return;
    // O que ficou retido (a seguinte não veio) ou por fundir (a seguinte acabou antes) entra como estava
    if (!held.empty() && !put(held.data(),int(held.size()/2),audioTail.load()-double(held.size()/2)/44100.0)) result = AVERROR_INVALIDDATA;
    if (run.mixIn && run.mixed < run.mixIn->size()/2) put(run.mixIn->data()+2*run.mixed,int(run.mixIn->size()/2-run.mixed),audioTail.load());
    if (!finishAudio() && result >= 0) result = AVERROR_INVALIDDATA;
    LOG("musica: fim AAC %llu quadros, video 0, PCM %.3f s, resultado %d",(unsigned long long)decoded,audioTail.load(),result);
    if (result < 0) audioFailure = result;
    else { deferredFailure = deferred; audioDone = true; }
  }
  player::Frame* take() {
    if (!playingAudio) return player::Player::take();
    maybePrepare();
    if (duration <= 0 && mediaDuration.load() > 0) duration = mediaDuration.load();
    if (audioFailure) { if (error.empty()) error = "console"; state = player::FAILED; if (audio) SDL_PauseAudioStreamDevice(audio); return nullptr; }
    int external = speakerPause.exchange(0);
    if (external) setPaused(external == 1,false);
    if (paused || state == player::FAILED || state == player::ENDED) return nullptr;
    uint64_t now = SDL_GetTicks();
    wantedOffsetMs = int(std::lround(nestOffset*1000));
    double queued = audioQueuedSec();
    double speaker = -1;
    auto route = output.load();
    if (speakerRequested && route == CAST) {
      SDL_LockMutex(nmu);
      if (nestState == 1 && now-nestStampMs < 8000) speaker = nestPos+(now-nestStampMs)/1000;
      SDL_UnlockMutex(nmu);
    }
    if (firstPts < 0 && (queued >= .12 || (audioDone && queued > 0))) {
      pictureReady = true;
      if (!readyMs) readyMs = now;
      if (!speakerRequested || speaker >= 0 || now-readyMs >= 1400) {
        firstPts = 0; wallStart = now; tickMs = now;
        screenSec = speaker >= 0 ? std::max(0.0,speaker+nestOffset) : 0;
        SDL_ResumeAudioStreamDevice(audio); state = player::PLAYING;
        LOG("musica: primeiro audio em %llu ms, video 0 quadros",(unsigned long long)(wallStart-openedMs));
      }
    }
    if (firstPts >= 0) {
      double tv = tvClock(0,queued), dt = std::max(0.0,(now-tickMs)/1000);
      double predicted = screenSec+dt;
      bool follow = speaker >= 0 && route == CAST;
      bool local = route == LOCAL || route == PRIMING;
      double cue = cueMs/1000.0;
      if (route == PRIMING && (mutedAt || (audible ? tv : predicted) >= cue-deviceMs/1000.0)) {
        local = false; if (!mutedAt) mutedAt = now;
      } else if (route != PRIMING) mutedAt = 0;
      double target = follow ? speaker+nestOffset : audible ? tv : predicted;
      screenSec = speakerRequested && !audible ? predicted+std::clamp(target-predicted,-dt*.15,dt*.15) : tv;
      if (route == PRIMING && cue >= 0) screenSec = std::min(screenSec,std::max(cue,predicted-dt));
      if (follow && mutedForCast.exchange(false)) screenSec = std::max(screenSec,speaker+nestOffset);
      tickMs = now; speakerTargetMs = masterMs = int(std::lround(screenSec*1000));
      if (handover.load() == 1 && !crossed.load() && screenSec >= handoverAt.load()) {   // a posição entrou na faixa seguinte
        // Só se a tela ainda a quer (o timer "no fim da faixa" ou a fila mudaram depois do aviso): senão a faixa termina aqui, sem tocar a seguinte
        if (nextTrack().id == joinId()) crossed = true;
        else if (screenSec >= handoverEnd.load()) endAtJoin();
      }
      bool on = local && (audible || std::fabs(tv-screenSec) <= .022);
      if (route == PRIMING && armed && mutedAt && now-mutedAt >= uint64_t(deviceMs) && deviceDrained() &&
          std::fabs(screenSec-cue) < .020 && audioTail.load()-cue >= .18) mutedForCast = true;
      if (on != audible || follow != tracking) LOG("som: %s, Nest %.3f TV %.3f musica %.3f",on ? "TV" : follow ? "Nest" : "aguardando",speaker,tv,screenSec);
      tracking = follow; tvSound(on); localPlaying = audible.load(); nest = follow;
      if (!on && screenSec-tv > .025) trimMs = int(std::lround(screenSec*1000));
      bool hold = !on && tv-screenSec > (reservePaused ? .010 : .035);
      if (hold != reservePaused) {
        reservePaused = hold;
        if (hold) SDL_PauseAudioStreamDevice(audio); else SDL_ResumeAudioStreamDevice(audio);
      }
      if (now >= tuneAt) {
        tuneAt = now+120;
        SDL_SetAudioStreamFrequencyRatio(audio,float(speakerRequested && !on ? 1+std::clamp((screenSec-tv)*1.2,-.35,.08) : 1));
      }
      lastPos = startAt+std::min(audioTail.load(),screenSec);
    }
    // O SDL do console pode guardar um resto do reamostrador que nunca sai da fila: parada por 1,5 s depois do fim do arquivo, conta como drenada
    if (audioDone && firstPts >= 0 && queued > 0) {
      if (std::fabs(queued-stuckQueued) > 1e-4) { stuckQueued = queued; stuckAt = now; }
      else if (now-stuckAt >= 1500) { if (!drainAt) LOG("musica: fila de audio parada em %.1f ms depois do fim, conta como drenada",queued*1000); queued = 0; }
    }
    if (audioDone && queued <= 0 && firstPts >= 0 && (!speakerRequested || screenSec >= audioTail.load()-.02)) {
      if (!drainAt) drainAt = SDL_GetTicks();
      if (SDL_GetTicks()-drainAt >= uint64_t(deviceMs+10)) {
        lastPos = startAt+audioTail.load();
        if (deferredFailure.load() < 0) audioFailure = deferredFailure.load(); else state = player::ENDED;   // a seguinte falhou: o erro é dela, não da que acabou inteira
      }
    }
    return nullptr;
  }
  void halt(bool stopSpeaker = true) {
    cancelFiles();
    player::Player::halt(stopSpeaker); playingAudio = false; handover = 0; crossed = false;
  }
};
}
