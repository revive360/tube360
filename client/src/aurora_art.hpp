// Capa, fundo e ícone do Tube360 no Aurora (docs/AURORA-ART.md). O XboxUnity não aceita capa de homebrew, então o Aurora deixa
// arquivos-placeholder de 2048 bytes em <raiz>\Data\GameData\58545542_<id>\ e o app troca SÓ o placeholder (ou o arquivo ausente)
// pela arte embutida. Arte de verdade, outro título, outro tamanho ou pasta que não existe: nada é tocado. Nunca derruba nem atrasa o app.
#pragma once
#include <algorithm>
#include <atomic>
#include <cctype>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <functional>
#include <memory>
#include <string>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>
#include "yt/thread.hpp"

// Do stb_image.h, que o main.cpp já compila (incluir o cabeçalho de novo repetiria a implementação).
extern int stbi_zlib_decode_buffer(char* obuffer, int olen, const char* ibuffer, int ilen);
// Gerada por tools/embed-aurora-art.py (client/aurora.cmake). Fraca: bancadas que linkam o main.cpp sem o arquivo gerado seguem sem arte.
extern "C" const unsigned char* tube360_aurora_art(const char* name, size_t* packedSize, size_t* size, uint32_t* hash) __attribute__((weak));

namespace aurora {
inline constexpr const char* kinds[] = {"GC58545542.asset", "BK58545542.asset", "GL58545542.asset"};  // capa, fundo, ícone + faixa
inline constexpr int kindCount = 3;
inline constexpr long long placeholderBytes = 2048;  // o que o Aurora cria; a arte nunca pode ter este tamanho, senão toda execução a trocaria de novo
inline constexpr size_t chunkBytes = 64 * 1024;

using Log = std::function<void(const std::string&)>;
using Stop = std::function<bool()>;
using Source = std::function<const std::vector<unsigned char>*(int kind)>;  // bytes do .asset; nullptr se a arte não existe ou está corrompida

struct Entry { enum Kind { Absent, File, Dir, Error } kind = Error; long long size = 0; };
// Costura dos testes: o app usa PosixFiles. Os métodos que podem falhar devolvem 0 ou o errno.
struct Files {
  virtual ~Files() = default;
  virtual std::vector<std::string> list(const std::string& dir, bool& ok) = 0;
  virtual Entry info(const std::string& path) = 0;
  virtual bool text(const std::string& path, size_t max, std::string& out) = 0;
  virtual int write(const std::string& path, const unsigned char* data, size_t size, const Stop& stop) = 0;  // cria; o chamador já tirou o que havia
  virtual bool same(const std::string& path, const unsigned char* data, size_t size) = 0;
  virtual int rename(const std::string& from, const std::string& to) = 0;
  virtual int remove(const std::string& path) = 0;
};

struct PosixFiles : Files {
  std::vector<std::string> list(const std::string& dir, bool& ok) override {
    std::vector<std::string> names;
    DIR* d = opendir(dir.c_str());
    ok = d != nullptr;
    if (!d) return names;
    while (dirent* e = readdir(d)) { names.push_back(e->d_name); if (names.size() >= 50000) break; }
    closedir(d);
    return names;
  }
  Entry info(const std::string& path) override {
    struct stat st;
    if (::stat(path.c_str(), &st) != 0) return {errno == ENOENT ? Entry::Absent : Entry::Error, 0};
    return {S_ISDIR(st.st_mode) ? Entry::Dir : Entry::File, (long long)st.st_size};
  }
  bool text(const std::string& path, size_t max, std::string& out) override {
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    char block[2048]; size_t n;
    out.clear();
    while ((n = std::fread(block, 1, sizeof block, f)) > 0 && out.size() < max) out.append(block, n);
    bool ok = !std::ferror(f);
    std::fclose(f);
    return ok;
  }
  int write(const std::string& path, const unsigned char* data, size_t size, const Stop& stop) override {
    int flags = O_WRONLY | O_CREAT | O_EXCL;
#ifdef O_NOFOLLOW
    flags |= O_NOFOLLOW;
#endif
    int fd = ::open(path.c_str(), flags, 0600);
    if (fd < 0) return errno ? errno : EIO;
    int error = 0;
    for (size_t at = 0; at < size && !error;) {
      if (stop()) { error = ECANCELED; break; }
      ssize_t n = ::write(fd, data + at, std::min(chunkBytes, size - at));
      if (n < 0 && errno == EINTR) continue;
      if (n <= 0) error = errno ? errno : EIO; else at += (size_t)n;
    }
    // No disco antes da troca (no console, NtFlushBuffersFile no handle): sem isso, cair a energia logo depois do rename pode deixar
    // o nome final com o conteúdo pela metade, e esse arquivo, que não tem 2048 bytes, o app nunca mais conserta.
    if (!error && ::fsync(fd)) error = errno ? errno : EIO;
    if (::close(fd) && !error) error = errno ? errno : EIO;
    return error;
  }
  bool same(const std::string& path, const unsigned char* data, size_t size) override {
    int fd = ::open(path.c_str(), O_RDONLY);
    if (fd < 0) return false;
    std::vector<unsigned char> block(chunkBytes);
    size_t at = 0; bool ok = true;
    for (;;) {
      ssize_t n = ::read(fd, block.data(), block.size());
      if (n < 0 && errno == EINTR) continue;
      if (n < 0) { ok = false; break; }
      if (n == 0) break;
      if (at + (size_t)n > size || std::memcmp(block.data(), data + at, (size_t)n)) { ok = false; break; }
      at += (size_t)n;
    }
    ::close(fd);
    return ok && at == size;
  }
  int rename(const std::string& from, const std::string& to) override { return std::rename(from.c_str(), to.c_str()) ? (errno ? errno : EIO) : 0; }
  int remove(const std::string& path) override { return ::unlink(path.c_str()) && errno != ENOENT ? (errno ? errno : EIO) : 0; }
};

// Só pasta de verdade do Tube360: "58545542_" e oito dígitos hexadecimais.
inline bool folderName(const std::string& name) {
  if (name.size() != 17 || name.compare(0, 9, "58545542_")) return false;
  return std::all_of(name.begin() + 9, name.end(), [](unsigned char c) { return std::isxdigit(c) != 0; });
}
// O placeholder do Aurora (27 medidos num console, todos iguais): 2048 bytes, "RXEA", a versão e nenhum tamanho, nem o total de textura
// nem o de alguma das 25 entradas. Cabeçalho com tamanho é arte (cortada ou não), e outro conteúdo de 2048 bytes não é do Aurora: ficam.
inline bool isPlaceholder(const std::string& b) {
  auto be32 = [&b](size_t at) { return (uint32_t)(unsigned char)b[at] << 24 | (uint32_t)(unsigned char)b[at + 1] << 16 | (uint32_t)(unsigned char)b[at + 2] << 8 | (unsigned char)b[at + 3]; };
  if (b.size() != (size_t)placeholderBytes || b.compare(0, 4, "RXEA") || be32(8)) return false;
  for (size_t entry = 0; entry < 25; ++entry) if (be32(0x14 + entry * 0x40 + 4)) return false;
  return true;
}
enum class Verdict { Replace, Keep, Unknown };
// Ausente ou placeholder do Aurora: troca. Outro tamanho, pasta, 2048 bytes com outro conteúdo: fica. Sem conseguir olhar: não se sabe.
inline Verdict judge(Files& fs, const std::string& file) {
  Entry e = fs.info(file);
  if (e.kind == Entry::Error) return Verdict::Unknown;
  if (e.kind == Entry::Absent) return Verdict::Replace;
  if (e.kind != Entry::File || e.size != placeholderBytes) return Verdict::Keep;
  std::string bytes;
  if (!fs.text(file, (size_t)placeholderBytes + 1, bytes)) return Verdict::Unknown;
  return isPlaceholder(bytes) ? Verdict::Replace : Verdict::Keep;
}

enum class Outcome { Wrote, Kept, Failed, Stopped };

// Um arquivo de uma pasta: grava ao lado, confere de novo o destino, troca e lê de volta.
inline Outcome place(Files& fs, const std::string& folder, int kind, const Source& source, const Log& say, const Stop& stop) {
  const std::string file = folder + "/" + kinds[kind], temp = file + ".tmp";
  const Verdict now = judge(fs, file);
  if (now == Verdict::Unknown) { say(std::string(kinds[kind]) + ": nao deu para ler o estado, deixado como esta"); return Outcome::Failed; }
  if (now == Verdict::Keep) return Outcome::Kept;
  if (stop()) return Outcome::Stopped;
  const std::vector<unsigned char>* art = source(kind);
  if (!art || art->size() <= (size_t)placeholderBytes) { say(std::string(kinds[kind]) + ": sem arte valida embutida"); return Outcome::Failed; }
  if (fs.info(temp).kind != Entry::Absent) fs.remove(temp);  // sobra de uma queda no meio da gravação; arquivo nosso
  int error = fs.write(temp, art->data(), art->size(), stop);
  if (error) {
    fs.remove(temp);
    if (error == ECANCELED) return Outcome::Stopped;
    say(std::string(kinds[kind]) + ": erro " + std::to_string(error) + " gravando ao lado");
    return Outcome::Failed;
  }
  if (judge(fs, file) != Verdict::Replace) { fs.remove(temp); return Outcome::Kept; }  // mudou enquanto gravava
  error = fs.rename(temp, file);
  if (error) { fs.remove(temp); say(std::string(kinds[kind]) + ": erro " + std::to_string(error) + " trocando"); return Outcome::Failed; }
  if (!fs.same(file, art->data(), art->size())) {
    fs.remove(file);  // gravou errado: sai da frente para o Aurora refazer o placeholder
    say(std::string(kinds[kind]) + ": a conferencia depois de gravar falhou, arquivo removido");
    return Outcome::Failed;
  }
  return Outcome::Wrote;
}

struct Result { int roots = 0, folders = 0, wrote = 0, kept = 0, failed = 0; bool stopped = false; };

// Cada raiz é a pasta do Aurora; só olha <raiz>/Data/GameData e só entra em 58545542_*.
inline Result apply(Files& fs, const std::vector<std::string>& roots, const Source& source, const Log& say, const Stop& stop) {
  Result r;
  static const char* words[] = {"gravou", "manteve", "falhou", "parou"};
  for (const auto& root : roots) {
    const std::string games = root + "/Data/GameData";
    bool ok = false;
    auto names = fs.list(games, ok);
    if (!ok) continue;
    ++r.roots;
    std::sort(names.begin(), names.end());
    for (const auto& name : names) {
      if (!folderName(name)) continue;
      const std::string folder = games + "/" + name;
      if (fs.info(folder).kind != Entry::Dir) continue;
      ++r.folders;
      std::string line = root + "/" + name;
      for (int kind = 0; kind < kindCount; ++kind) {
        Outcome o = stop() ? Outcome::Stopped : place(fs, folder, kind, source, say, stop);
        r.wrote += o == Outcome::Wrote; r.kept += o == Outcome::Kept; r.failed += o == Outcome::Failed; r.stopped |= o == Outcome::Stopped;
        line += std::string(" ") + std::string(kinds[kind], 2) + "=" + words[(int)o];
      }
      say(line);
      if (r.stopped) return r;
    }
  }
  return r;
}

// ---- onde fica o Aurora ----

// Barras para '/', sem barra final e com os apelidos de unidade que o xsdk conhece (usb = usb0, hdd1 = hdd). "" se não serve.
inline std::string normalize(const std::string& path) {
  std::string drive, rest = path;
  size_t colon = path.find(':'), separator = path.find_first_of("/\\");
  if (colon != std::string::npos && (separator == std::string::npos || colon < separator)) {
    drive = path.substr(0, colon);
    for (auto& c : drive) c = (char)std::tolower((unsigned char)c);
    if (drive == "usb") drive = "usb0";
    if (drive == "hdd1") drive = "hdd";
    rest = path.substr(colon + 1);
  } else if (rest.empty() || (rest[0] != '/' && rest[0] != '\\')) {
    return "";  // nem unidade nem caminho absoluto
  }
  std::string out = drive.empty() ? "" : drive + ":";
  int parts = 0;
  for (size_t at = 0; at < rest.size();) {
    size_t end = rest.find_first_of("/\\", at);
    std::string part = rest.substr(at, end == std::string::npos ? std::string::npos : end - at);
    at = end == std::string::npos ? rest.size() : end + 1;
    if (part.empty() || part == ".") continue;
    if (part == ".." || ++parts > 8 || part.size() > 64) return "";
    out += "/" + part;
  }
  return parts ? out : "";
}

// O "Default =" da seção [Paths] de um launch.ini do DashLaunch (é o Aurora quando está no pendrive ou no HD); "" se não houver.
inline std::string defaultTarget(const std::string& ini) {
  bool paths = false;
  size_t at = 0;
  while (at <= ini.size()) {
    size_t end = ini.find('\n', at);
    std::string line = ini.substr(at, end == std::string::npos ? std::string::npos : end - at);
    at = end == std::string::npos ? ini.size() + 1 : end + 1;
    auto trim = [](std::string s) {
      size_t a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
      return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
    };
    line = trim(line);
    if (line.empty() || line[0] == ';') continue;
    if (line[0] == '[') {
      std::string section = line.substr(1, line.find(']') == std::string::npos ? std::string::npos : line.find(']') - 1);
      for (auto& c : section) c = (char)std::tolower((unsigned char)c);
      paths = section == "paths";
      continue;
    }
    size_t eq = line.find('=');
    if (!paths || eq == std::string::npos) continue;
    std::string key = trim(line.substr(0, eq));
    for (auto& c : key) c = (char)std::tolower((unsigned char)c);
    if (key == "default") return trim(line.substr(eq + 1));
  }
  return "";
}

// A pasta do Aurora vem do launch.ini de cada unidade; sem isso, as raízes comuns. Sem repetição (Usb: e Usb0: são a mesma).
inline std::vector<std::string> roots(Files& fs) {
  static const char* drives[] = {"usb0", "hdd", "usb1", "usb2"};
  std::vector<std::string> found;
  auto add = [&](const std::string& root) {
    if (root.empty()) return;
    for (const auto& have : found) if (!strcasecmp(have.c_str(), root.c_str())) return;
    found.push_back(root);
  };
  for (const char* drive : drives) {
    std::string ini;
    if (!fs.text(std::string(drive) + ":/launch.ini", 64 * 1024, ini)) continue;
    std::string target = normalize(defaultTarget(ini));
    size_t slash = target.rfind('/');
    if (slash != std::string::npos && slash > 0) add(target.substr(0, slash));
  }
  for (const char* drive : drives) add(std::string(drive) + ":/Aurora");
  return found;
}

// A arte embutida (zlib dentro do xex), descomprimida só quando uma pasta precisa dela e conferida (tamanho, cabeçalho e FNV-1a) antes de ir para o disco.
inline uint32_t fnv1a(const unsigned char* data, size_t size) {
  uint32_t hash = 2166136261u;
  for (size_t i = 0; i < size; ++i) hash = (hash ^ data[i]) * 16777619u;
  return hash;
}
using Lookup = const unsigned char* (*)(const char* name, size_t* packedSize, size_t* size, uint32_t* hash);
struct Embedded {
  Lookup lookup = tube360_aurora_art;
  std::vector<unsigned char> cache[kindCount];
  bool tried[kindCount] = {};
  const std::vector<unsigned char>* operator()(int kind) {
    if (kind < 0 || kind >= kindCount) return nullptr;
    if (tried[kind]) return cache[kind].empty() ? nullptr : &cache[kind];
    tried[kind] = true;
    size_t packed = 0, size = 0;
    uint32_t hash = 0;
    const unsigned char* data = lookup ? lookup(kinds[kind], &packed, &size, &hash) : nullptr;
    if (!data || size <= (size_t)placeholderBytes || size > 4u * 1024 * 1024 || packed == 0 || packed > 4u * 1024 * 1024) return nullptr;
    std::vector<unsigned char> out(size);
    int n = stbi_zlib_decode_buffer((char*)out.data(), (int)size, (const char*)data, (int)packed);
    if (n != (int)size || std::memcmp(out.data(), "RXEA", 4) || fnv1a(out.data(), size) != hash) return nullptr;
    cache[kind] = std::move(out);
    return &cache[kind];
  }
};

// Uma vez por execução, numa thread de fundo e baixa prioridade, só depois de alguns segundos. O destrutor pede parada e espera pouco:
// uma gravação travada no pendrive não prende a saída (a thread é solta e termina sozinha).
class Runner {
public:
  struct Config {
    std::shared_ptr<Files> files = std::make_shared<PosixFiles>();
    std::function<std::vector<std::string>(Files&)> roots = [](Files& fs) { return aurora::roots(fs); };
    Source source;
    Log log;
    unsigned delayMs = 5000, exitWaitMs = 1000;
  };
  struct State {
    Config config;
    std::atomic<bool> stop{false}, done{false};
    Result result;
  };
  explicit Runner(Config config) {
    if (!config.source) { auto embedded = std::make_shared<Embedded>(); config.source = [embedded](int kind) { return (*embedded)(kind); }; }
    state = std::make_shared<State>();
    state->config = std::move(config);
    auto* own = new std::shared_ptr<State>(state);
    thread = yt::worker(entry, "aurora-art", own);
    if (!thread) { delete own; state->done = true; if (state->config.log) state->config.log("nao deu para criar a thread, sem arte nesta execucao"); }
  }
  // O app: no console tudo vem do lugar certo; no PC XT_AURORA_ROOT aponta uma árvore falsa e XT_AURORA_DELAY_MS tira a espera (só para os testes).
  Runner(const std::string& assets, Log log) : Runner(production(assets, std::move(log))) {}
  Runner(const Runner&) = delete;
  Runner& operator=(const Runner&) = delete;
  ~Runner() { stop(); }
  // Pede parada e espera pouco; uma gravação travada no pendrive fica para trás. Pode ser chamada de novo sem efeito.
  void stop() {
    if (!state) return;
    state->stop = true;
    for (unsigned waited = 0; waited < state->config.exitWaitMs && !state->done; waited += 10) SDL_Delay(10);
    if (thread) { if (state->done) SDL_WaitThread(thread, nullptr); else SDL_DetachThread(thread); thread = nullptr; }
  }
  bool finished() const { return state->done; }
  Result result() const { return state->result; }
private:
  std::shared_ptr<State> state;
  SDL_Thread* thread = nullptr;

  static Config production(const std::string& assets, Log log) {
    Config config;
    config.log = std::move(log);
#ifndef __XSDK__
    if (const char* root = std::getenv("XT_AURORA_ROOT")) config.roots = [root = std::string(root)](Files&) { return std::vector<std::string>{root}; };
    if (const char* delay = std::getenv("XT_AURORA_DELAY_MS")) config.delayMs = (unsigned)std::atoi(delay);
#endif
    PosixFiles disk;
    if (disk.info(assets + "no-aurora-art.txt").kind == Entry::File) { config.roots = [](Files&) { return std::vector<std::string>{}; }; if (config.log) config.log("desligado por no-aurora-art.txt"); }
    return config;
  }
  static int entry(void* data) {
    std::unique_ptr<std::shared_ptr<State>> own(static_cast<std::shared_ptr<State>*>(data));
    State& s = **own;
    try {
      auto say = [&s](const std::string& line) { if (!s.stop && s.config.log) s.config.log(line); };
      for (unsigned waited = 0; waited < s.config.delayMs && !s.stop; waited += 50) SDL_Delay(50);
      if (!s.stop) {
        auto roots = s.config.roots(*s.config.files);
        s.result = apply(*s.config.files, roots, s.config.source, say, [&s] { return s.stop.load(); });
        const Result& r = s.result;
        say("raizes com GameData=" + std::to_string(r.roots) + " pastas=" + std::to_string(r.folders) + " gravou=" + std::to_string(r.wrote) +
            " manteve=" + std::to_string(r.kept) + " falhou=" + std::to_string(r.failed) + (r.stopped ? " (parou antes do fim)" : ""));
      }
    } catch (...) {
      if (!s.stop && s.config.log) s.config.log("excecao interrompeu a gravacao; o app segue");
    }
    s.config.source = nullptr;  // a arte descomprimida (até 1,7 MB) não fica presa até o app fechar; a thread não roda de novo
    s.done = true;
    return 0;
  }
};
}
