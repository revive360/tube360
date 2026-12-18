// Capa do Aurora (client/src/aurora_art.hpp) numa árvore falsa de Aurora em pasta temporária: só o placeholder de 2048 bytes ou o arquivo
// ausente muda, nada fora de 58545542_*, a segunda execução não grava, falhas viram log e o app não trava. Uso: aurora-art-test [PASTA_TEMPORARIA]
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#include "stb_image.h"
#include "aurora_art.hpp"
#include <chrono>
#include <condition_variable>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <set>
#include <sstream>
#include <sys/syscall.h>
#include <thread>

namespace fs = std::filesystem;
using namespace aurora;
using Bytes = std::vector<unsigned char>;
static int fails = 0, checks = 0;
#define CHECK(c) do { ++checks; if (!(c)) { std::printf("FALHOU: %s (linha %d)\n", #c, __LINE__); ++fails; } } while (0)

// O fsync do app passa por aqui (a definição do executável vem antes da libc): registra qual arquivo foi para o disco e em que ordem,
// e deixa o teste fazer o flush falhar. No console o mesmo ::fsync é o do xsdk (NtFlushBuffersFile no handle).
static std::mutex diskMutex;
static std::vector<std::string> diskEvents;  // "fsync <caminho>" e "rename <destino>", na ordem
static int fsyncFailures = 0;                // > 0: os próximos fsync falham com EIO
extern "C" int fsync(int fd) {
  char link[64], path[4096];
  std::snprintf(link, sizeof link, "/proc/self/fd/%d", fd);
  ssize_t n = readlink(link, path, sizeof path - 1);
  std::lock_guard<std::mutex> lock(diskMutex);
  diskEvents.push_back("fsync " + std::string(path, n > 0 ? (size_t)n : 0));
  if (fsyncFailures > 0) { --fsyncFailures; errno = EIO; return -1; }
  return (int)syscall(SYS_fsync, fd);
}
static void diskEvent(const std::string& line) { std::lock_guard<std::mutex> lock(diskMutex); diskEvents.push_back(line); }

static Bytes pattern(size_t size, unsigned char seed, bool header = true) {
  Bytes b(size);
  for (size_t i = 0; i < size; ++i) b[i] = (unsigned char)(seed + i * 7);
  if (header) std::memcpy(b.data(), "RXEA", 4);
  return b;
}
static void put(const fs::path& path, const Bytes& data) {
  fs::create_directories(path.parent_path());
  std::ofstream(path, std::ios::binary).write((const char*)data.data(), (std::streamsize)data.size());
}
static Bytes get(const fs::path& path) {
  std::ifstream in(path, std::ios::binary);
  return Bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

// A arte de teste: pequena, distinta por tipo (a capa nunca pode cair no arquivo do fundo).
static const Bytes art[3] = {pattern(9000, 1), pattern(12000, 2), pattern(7000, 3)};
// O placeholder que o Aurora grava: "RXEA", versão 1 e zeros até 2048 bytes (os 27 medidos num console em 2026-12-06 têm o mesmo md5, 98842c4b...).
static Bytes auroraPlaceholder(uint32_t version = 1) {
  Bytes b(2048, 0);
  std::memcpy(b.data(), "RXEA", 4);
  b[4] = (unsigned char)(version >> 24); b[5] = (unsigned char)(version >> 16); b[6] = (unsigned char)(version >> 8); b[7] = (unsigned char)version;
  return b;
}
static const Bytes placeholder = auroraPlaceholder();
static const Bytes realArt = pattern(5000, 99);
static Source artSource() { return [](int kind) { return &art[kind]; }; }
static Stop never() { return [] { return false; }; }

struct Tree {
  fs::path base, aurora, games;
  explicit Tree(const fs::path& where, const std::string& name) {
    base = where / name;
    fs::remove_all(base);
    aurora = base / "Aurora";
    games = aurora / "Data" / "GameData";
    fs::create_directories(games);
  }
  fs::path folder(const std::string& id) const { return games / id; }
  void placeholders(const std::string& id, bool gc = true, bool bk = true, bool gl = true) const {
    if (gc) put(folder(id) / "GC58545542.asset", placeholder);
    if (bk) put(folder(id) / "BK58545542.asset", placeholder);
    if (gl) put(folder(id) / "GL58545542.asset", placeholder);
  }
  std::string root() const { return aurora.string(); }
};

// Retrato da árvore: o que mudou entre dois retratos é tudo o que o app tocou.
static std::map<std::string, std::string> snapshot(const fs::path& base) {
  std::map<std::string, std::string> out;
  for (auto it = fs::recursive_directory_iterator(base, fs::directory_options::skip_permission_denied); it != fs::recursive_directory_iterator(); ++it) {
    std::string rel = fs::relative(it->path(), base).string();
    if (it->is_directory()) { out[rel] = "dir"; continue; }
    auto time = fs::last_write_time(it->path()).time_since_epoch().count();
    out[rel] = "file " + std::to_string(fs::file_size(it->path())) + " " + std::to_string(fnv1a(get(it->path()).data(), fs::file_size(it->path()))) + " " + std::to_string(time);
  }
  return out;
}
static std::set<std::string> changed(const std::map<std::string, std::string>& a, const std::map<std::string, std::string>& b) {
  std::set<std::string> out;
  for (const auto& [k, v] : a) { auto f = b.find(k); if (f == b.end() || f->second != v) out.insert(k); }
  for (const auto& [k, v] : b) if (!a.count(k)) out.insert(k);
  return out;
}
static bool allowedChange(const std::string& rel) {  // Aurora/Data/GameData/58545542_XXXXXXXX/{GC,BK,GL}58545542.asset e nada mais
  std::string prefix = "Aurora/Data/GameData/";
  if (rel.compare(0, prefix.size(), prefix)) return false;
  std::string rest = rel.substr(prefix.size());
  size_t slash = rest.find('/');
  if (slash == std::string::npos || !folderName(rest.substr(0, slash))) return false;
  std::string file = rest.substr(slash + 1);
  return file == "GC58545542.asset" || file == "BK58545542.asset" || file == "GL58545542.asset";
}

// Registra o que o app faz no disco e deixa os testes forçarem falhas.
struct Spy : PosixFiles {
  int writes = 0, renames = 0, removes = 0, lists = 0;
  std::function<int(const std::string&, int)> onWrite;        // devolve errno para falhar antes de gravar
  size_t partialBytes = 0;                                    // com onWrite falhando: grava este tanto antes (deixa um .tmp pela metade)
  std::function<void(const std::string&)> afterWrite;
  std::function<int(const std::string&)> onRename;
  std::function<bool(const std::string&)> sameResult;
  std::function<std::vector<std::string>(const std::string&, bool&)> onList;
  std::function<Entry(const std::string&)> onInfo;
  int write(const std::string& path, const unsigned char* data, size_t size, const Stop& stop) override {
    ++writes;
    if (onWrite) if (int e = onWrite(path, writes)) { if (partialBytes) PosixFiles::write(path, data, std::min(partialBytes, size), never()); return e; }
    int e = PosixFiles::write(path, data, size, stop);
    if (!e && afterWrite) afterWrite(path);
    return e;
  }
  int rename(const std::string& from, const std::string& to) override { ++renames; if (onRename) if (int e = onRename(to)) return e; return PosixFiles::rename(from, to); }
  int remove(const std::string& path) override { ++removes; return PosixFiles::remove(path); }
  bool same(const std::string& path, const unsigned char* data, size_t size) override { return sameResult ? sameResult(path) : PosixFiles::same(path, data, size); }
  std::vector<std::string> list(const std::string& dir, bool& ok) override { ++lists; return onList ? onList(dir, ok) : PosixFiles::list(dir, ok); }
  Entry info(const std::string& path) override { if (onInfo) { Entry e = onInfo(path); if (e.kind != Entry::Error || e.size != -1) return e; } return PosixFiles::info(path); }
};
// Mapeia "usb0:" e "hdd:" para pastas do teste, como o xsdk mapeia as unidades do console.
struct Mapped : Spy {
  std::map<std::string, fs::path> drives;
  std::string map(const std::string& p) const {
    size_t c = p.find(':');
    if (c != std::string::npos) { auto d = drives.find(p.substr(0, c)); if (d != drives.end()) return d->second.string() + p.substr(c + 1); }
    return p;
  }
  bool text(const std::string& p, size_t m, std::string& out) override { return PosixFiles::text(map(p), m, out); }
};

struct Lines {
  std::vector<std::string> all;
  Log log() { return [this](const std::string& s) { all.push_back(s); }; }
  int matching(const std::string& needle) const { int n = 0; for (const auto& l : all) n += l.find(needle) != std::string::npos; return n; }
};

// O disco de verdade (o que o console usa): criar só o que não existe, parar no meio, comparar byte a byte.
static void testPosix(const fs::path& where) {
  Tree t(where, "posix");
  PosixFiles disk;
  const std::string a = (t.base / "a.bin").string();
  Bytes big = pattern(200 * 1024, 5, false);
  CHECK(disk.write(a, big.data(), big.size(), never()) == 0 && get(a) == big);
  CHECK(disk.write(a, big.data(), 10, never()) == EEXIST && get(a) == big);                       // nunca grava por cima: O_EXCL
  CHECK(disk.same(a, big.data(), big.size()) && !disk.same(a, big.data(), big.size() - 1) && !disk.same(a, big.data(), big.size() + 1));
  Bytes other = big; other[big.size() - 1] ^= 1;
  CHECK(!disk.same(a, other.data(), other.size()) && !disk.same((t.base / "nao-existe").string(), big.data(), 1));
  const std::string b = (t.base / "b.bin").string();
  CHECK(disk.write(b, big.data(), big.size(), [] { return true; }) == ECANCELED);               // pedido de parada antes de começar
  disk.remove(b);
  int calls = 0;
  CHECK(disk.write(b, big.data(), big.size(), [&] { return ++calls > 1; }) == ECANCELED && fs::file_size(b) == chunkBytes);  // parou depois de um pedaço
  CHECK(disk.remove(b) == 0 && disk.remove(b) == 0 && !fs::exists(b));
  fs::create_symlink(t.base / "alvo.txt", t.base / "link.bin");
  CHECK(disk.write((t.base / "link.bin").string(), big.data(), 10, never()) != 0 && !fs::exists(t.base / "alvo.txt"));
  put(t.base / "arquivo", pattern(2048, 0));
  CHECK(disk.info(a).kind == Entry::File && disk.info(a).size == (long long)big.size() && disk.info(t.base.string()).kind == Entry::Dir);
  CHECK(disk.info((t.base / "nao-existe").string()).kind == Entry::Absent && disk.info((t.base / "arquivo/dentro").string()).kind == Entry::Error);
  CHECK(disk.rename(a, (t.base / "c.bin").string()) == 0 && !fs::exists(a) && fs::exists(t.base / "c.bin"));
  CHECK(disk.rename(a, (t.base / "d.bin").string()) == ENOENT);
  bool ok = true;
  CHECK(disk.list((t.base / "nao-existe").string(), ok).empty() && !ok);
  std::string out;
  CHECK(!disk.text((t.base / "nao-existe").string(), 100, out) && disk.text((t.base / "arquivo").string(), 100, out) && out.size() >= 100 && out.size() < 100 + 2048);
}

static void testNames() {
  CHECK(folderName("58545542_0000003F") && folderName("58545542_0000003f") && folderName("58545542_00000000"));
  CHECK(!folderName("58545542_000000") && !folderName("58545542_000000000") && !folderName("58545542_0000003G") && !folderName("58545542"));
  CHECK(!folderName("4D530919_00000001") && !folderName("58545543_00000001") && !folderName("x58545542_0000003F") && !folderName("") && !folderName("58545542-0000003F"));
  CHECK(normalize("Usb:\\Aurora\\Aurora.xex") == "usb0:/Aurora/Aurora.xex");
  CHECK(normalize("Hdd1:\\Aurora\\Aurora.xex") == "hdd:/Aurora/Aurora.xex" && normalize("HDD:/Aurora") == "hdd:/Aurora");
  CHECK(normalize("Usb0:\\Aurora\\\\Data\\.\\x") == "usb0:/Aurora/Data/x");
  CHECK(normalize("Usb:\\Aurora\\..\\..\\x").empty() && normalize("Aurora\\Aurora.xex").empty() && normalize("").empty() && normalize("Usb:").empty());
  CHECK(normalize("\\Device\\Mass0\\Aurora\\Aurora.xex") == "/Device/Mass0/Aurora/Aurora.xex");
  CHECK(normalize("Usb:\\a\\b\\c\\d\\e\\f\\g\\h\\i\\j").empty());  // fundo demais para ser o Aurora
}

static void testIni() {
  CHECK(defaultTarget("[Paths]\nDefault = Usb:\\Aurora\\Aurora.xex\n") == "Usb:\\Aurora\\Aurora.xex");
  CHECK(defaultTarget("; c\r\n[Paths]\r\nBUT_A = \r\ndefault=Hdd:\\Aurora\\Aurora.xex \r\nGuide = x\r\n") == "Hdd:\\Aurora\\Aurora.xex");
  CHECK(defaultTarget("[Paths]\nDefault = \n").empty());                                          // vazio = dashboard do console
  CHECK(defaultTarget("[Settings]\nDefault = Usb:\\Errado\\x.xex\n[Paths]\nBUT_A = \n").empty());  // outra seção não vale
  CHECK(defaultTarget("Default = Usb:\\Antes\\x.xex\n[Paths]\n").empty());                          // fora de qualquer seção não vale
  CHECK(defaultTarget("[Paths]\n; Default = Usb:\\Comentado\\x.xex\nDefault = Usb:\\Certo\\x.xex\n") == "Usb:\\Certo\\x.xex");
  CHECK(defaultTarget("").empty() && defaultTarget("lixo sem igual\n[Paths\nDefault").empty());
}

static void testRoots(const fs::path& where) {
  Tree t(where, "roots");
  Mapped fsys;
  fsys.drives = {{"usb0", t.base / "usb0"}, {"hdd", t.base / "hdd"}, {"usb1", t.base / "usb1"}, {"usb2", t.base / "usb2"}};
  // sem launch.ini: as raízes comuns, sem repetir
  auto plain = roots(fsys);
  CHECK((plain == std::vector<std::string>{"usb0:/Aurora", "hdd:/Aurora", "usb1:/Aurora", "usb2:/Aurora"}));
  // o Pedro: Default = Usb:\Aurora\Aurora.xex no Usb0:\launch.ini vira a mesma raiz de usb0:/Aurora (sem repetição)
  put(t.base / "usb0/launch.ini", Bytes{}); { std::ofstream(t.base / "usb0/launch.ini") << "[Paths]\r\nDefault = Usb:\\Aurora\\Aurora.xex\r\n"; }
  auto same = roots(fsys);
  CHECK(same.size() == 4 && same[0] == "usb0:/Aurora");
  // Aurora em outra pasta e em outra unidade: o launch.ini vem primeiro
  { std::ofstream(t.base / "usb0/launch.ini") << "[Paths]\nDefault = Hdd1:\\Jogos\\Aurora2\\Aurora.xex\n"; }
  auto moved = roots(fsys);
  CHECK(moved.size() == 5 && moved[0] == "hdd:/Jogos/Aurora2" && moved[1] == "usb0:/Aurora");
  // um .. no caminho não vira raiz
  { std::ofstream(t.base / "usb0/launch.ini") << "[Paths]\nDefault = Usb:\\..\\..\\fora\\x.xex\n"; }
  CHECK(roots(fsys).size() == 4);
  // launch.ini enorme e lixo: só lê o começo e não cai
  { std::ofstream out(t.base / "usb0/launch.ini"); out << "[Paths]\n"; for (int i = 0; i < 40000; ++i) out << "; " << i << "\n"; out << "Default = Usb:\\Longe\\x.xex\n"; }
  CHECK(roots(fsys).size() == 4);
}

static void testTree(const fs::path& where) {
  Tree t(where, "tree");
  // 1: tudo placeholder
  t.placeholders("58545542_00000001");
  // 2: arte de verdade (outro tamanho): intocada
  for (auto n : {"GC", "BK", "GL"}) put(t.folder("58545542_00000002") / (std::string(n) + "58545542.asset"), realArt);
  // 3: capa ausente, fundo placeholder, ícone com arte
  put(t.folder("58545542_00000003") / "BK58545542.asset", placeholder);
  put(t.folder("58545542_0000000a") / "GL58545542.asset", realArt);  // hex minúsculo também é pasta nossa; GC e BK ausentes
  // 4: tamanhos vizinhos de 2048 não são placeholder
  put(t.folder("58545542_00000004") / "GC58545542.asset", pattern(2047, 5));
  put(t.folder("58545542_00000004") / "BK58545542.asset", pattern(2049, 5));
  put(t.folder("58545542_00000004") / "GL58545542.asset", Bytes{});
  // 5: um item com o nome de arquivo é uma pasta: não é arquivo
  fs::create_directories(t.folder("58545542_00000005") / "GC58545542.asset");
  t.placeholders("58545542_00000005", false, true, true);
  // 6: outro título, com placeholders (inclusive com o nome de arquivo do Tube360): intocado
  t.placeholders("4D530919_00000001");
  put(t.folder("4D530919_00000001") / "GC4D530919.asset", placeholder);
  // 7: nomes parecidos que não são pasta do Tube360, e um ARQUIVO com nome de pasta
  t.placeholders("58545542_0000001");
  t.placeholders("58545542_000000001");
  t.placeholders("58545542_0000000Z");
  t.placeholders("58545542");
  put(t.games / "58545542_00000006", placeholder);
  // 8: o resto do Aurora e do console: intocado
  put(t.aurora / "Data/Databases/content.db", pattern(3000, 42));
  put(t.aurora / "Data/GameData/leia.txt", pattern(100, 1, false));
  put(t.base / "usb0/launch.ini", pattern(300, 8, false));
  put(t.base / "Aurora2/Data/GameData/58545542_00000001/GC58545542.asset", placeholder);  // outro Aurora que não está na lista de raízes
  put(t.aurora / "Aurora.xex", pattern(4096, 77));

  auto before = snapshot(t.base);
  Spy spy; Lines lines;
  Result r = apply(spy, {t.root()}, artSource(), lines.log(), never());
  auto after = snapshot(t.base);
  auto diff = changed(before, after);
  for (const auto& d : diff) CHECK(allowedChange(d));
  CHECK(r.roots == 1);

  auto file = [&](const std::string& id, const char* kind) { return t.folder(id) / (std::string(kind) + "58545542.asset"); };
  CHECK(get(file("58545542_00000001", "GC")) == art[0] && get(file("58545542_00000001", "BK")) == art[1] && get(file("58545542_00000001", "GL")) == art[2]);
  for (auto n : {"GC", "BK", "GL"}) CHECK(get(file("58545542_00000002", n)) == realArt);
  CHECK(get(file("58545542_00000003", "GC")) == art[0] && get(file("58545542_00000003", "BK")) == art[1] && get(file("58545542_00000003", "GL")) == art[2]);  // ausentes entram
  CHECK(get(file("58545542_0000000a", "GL")) == realArt && get(file("58545542_0000000a", "GC")) == art[0] && get(file("58545542_0000000a", "BK")) == art[1]);
  CHECK(get(file("58545542_00000004", "GC")) == pattern(2047, 5) && get(file("58545542_00000004", "BK")) == pattern(2049, 5) && get(file("58545542_00000004", "GL")).empty());
  CHECK(fs::is_directory(file("58545542_00000005", "GC")) && get(file("58545542_00000005", "BK")) == art[1] && get(file("58545542_00000005", "GL")) == art[2]);
  CHECK(get(file("4D530919_00000001", "GC")) == placeholder && get(t.folder("4D530919_00000001") / "GC4D530919.asset") == placeholder);
  CHECK(get(t.games / "58545542_0000001/GC58545542.asset") == placeholder && get(t.games / "58545542_000000001/BK58545542.asset") == placeholder);
  CHECK(get(t.games / "58545542_0000000Z/GL58545542.asset") == placeholder && get(t.games / "58545542/GC58545542.asset") == placeholder);
  CHECK(get(t.games / "58545542_00000006") == placeholder);
  CHECK(get(t.base / "Aurora2/Data/GameData/58545542_00000001/GC58545542.asset") == placeholder);
  CHECK(get(t.aurora / "Data/Databases/content.db") == pattern(3000, 42) && get(t.aurora / "Aurora.xex") == pattern(4096, 77));
  // quantos arquivos mudaram: 3 + 3 + 3 (GC, BK, GL ausentes no 0a: só GC e BK) ... contado pelo resultado
  CHECK(r.folders == 6 && r.wrote == 3 + 2 + 3 + 2);  // 00000001: 3, 0000000a: 2, 00000003: 3, 00000005: BK e GL
  CHECK(r.wrote == spy.renames && r.wrote == (int)diff.size());
  for (const auto& e : fs::recursive_directory_iterator(t.base)) CHECK(e.path().extension() != ".tmp");
  CHECK(lines.matching("58545542_00000001") == 1 && lines.matching("58545542_00000002") == 1 && lines.matching("4D530919") == 0);  // uma linha por pasta
  CHECK(lines.matching("GC=gravou BK=gravou GL=gravou") == 2 && lines.matching("GC=manteve BK=manteve GL=manteve") >= 2);

  // segunda execução: nada é gravado, trocado nem tocado (nem a data dos arquivos)
  auto snap2 = snapshot(t.base);
  Spy again; Lines lines2;
  Result r2 = apply(again, {t.root()}, artSource(), lines2.log(), never());
  CHECK(r2.wrote == 0 && r2.failed == 0 && again.writes == 0 && again.renames == 0 && again.removes == 0);
  CHECK(changed(snap2, snapshot(t.base)).empty());
}

// 2048 bytes não bastam: só troca o que tem a cara do placeholder do Aurora (RXEA, nenhuma entrada com tamanho). Outro conteúdo
// de 2048 bytes (cabeçalho de arte cortada, lixo, outro formato) é do usuário ou do Aurora e fica.
static void testPlaceholderLook(const fs::path& where) {
  Tree t(where, "cara-do-placeholder");
  const Bytes letters(2048, 'X');                                                  // não é RXEA
  const Bytes gcHeader = [] { Bytes b = get(fs::path(AURORA_ART_DIR) / "GC58545542.asset"); b.resize(2048); return b; }();  // arte cortada no cabeçalho
  Bytes oneEntry = placeholder;
  oneEntry[0x14 + 3 * 0x40 + 7] = 0x40;                                            // RXEA vazio, mas a entrada 3 diz 64 bytes
  Bytes total = placeholder;
  total[11] = 0x80;                                                                // RXEA vazio, mas o total de textura diz 128 bytes
  put(t.folder("58545542_00000007") / "GC58545542.asset", letters);
  put(t.folder("58545542_00000007") / "BK58545542.asset", gcHeader);
  put(t.folder("58545542_00000007") / "GL58545542.asset", oneEntry);
  put(t.folder("58545542_00000008") / "GC58545542.asset", total);
  put(t.folder("58545542_00000008") / "BK58545542.asset", auroraPlaceholder(2));  // outra versão do Aurora: a cara é a mesma
  put(t.folder("58545542_00000008") / "GL58545542.asset", placeholder);
  const Bytes zeros(2048, 0);                                                      // zeros sem RXEA: não é do Aurora
  put(t.folder("58545542_00000009") / "GC58545542.asset", zeros);
  put(t.folder("58545542_00000009") / "BK58545542.asset", realArt);
  put(t.folder("58545542_00000009") / "GL58545542.asset", realArt);
  auto before = snapshot(t.base);
  Spy spy; Lines lines;
  Result r = apply(spy, {t.root()}, artSource(), lines.log(), never());
  CHECK(get(t.folder("58545542_00000007") / "GC58545542.asset") == letters);
  CHECK(get(t.folder("58545542_00000007") / "BK58545542.asset") == gcHeader);
  CHECK(get(t.folder("58545542_00000007") / "GL58545542.asset") == oneEntry);
  CHECK(get(t.folder("58545542_00000008") / "GC58545542.asset") == total);
  CHECK(get(t.folder("58545542_00000009") / "GC58545542.asset") == zeros);
  CHECK(get(t.folder("58545542_00000008") / "BK58545542.asset") == art[1] && get(t.folder("58545542_00000008") / "GL58545542.asset") == art[2]);
  CHECK(r.wrote == 2 && r.kept == 7 && r.failed == 0 && spy.writes == 2);
  CHECK(lines.matching("58545542_00000007 GC=manteve BK=manteve GL=manteve") == 1);
  auto diff = changed(before, snapshot(t.base));
  CHECK(diff.size() == 2 && diff.count("Aurora/Data/GameData/58545542_00000008/BK58545542.asset") && diff.count("Aurora/Data/GameData/58545542_00000008/GL58545542.asset"));
  // ilegível: um placeholder que não se deixa ler não é trocado e o log diz (o estado não é conhecido)
  Tree u(where, "cara-ilegivel");
  u.placeholders("58545542_00000001");
  fs::permissions(u.folder("58545542_00000001") / "GC58545542.asset", fs::perms::none);
  Spy spy2; Lines lines2;
  Result r2 = apply(spy2, {u.root()}, artSource(), lines2.log(), never());
  fs::permissions(u.folder("58545542_00000001") / "GC58545542.asset", fs::perms::owner_read | fs::perms::owner_write);
  if (geteuid() != 0) {  // root lê mesmo sem permissão
    CHECK(get(u.folder("58545542_00000001") / "GC58545542.asset") == placeholder && r2.failed == 1 && r2.wrote == 2);
    CHECK(lines2.matching("GC58545542.asset: nao deu para ler o estado") == 1);
  }
  // cresceu entre o stat (2048) e a leitura: o que se leu é que decide; RXEA vazio seguido de mais dados não é o placeholder
  Tree g(where, "cara-cresceu");
  Bytes grown = placeholder;
  grown.resize(4096, 0);
  put(g.folder("58545542_00000001") / "GC58545542.asset", grown);
  put(g.folder("58545542_00000001") / "BK58545542.asset", realArt);
  put(g.folder("58545542_00000001") / "GL58545542.asset", realArt);
  Spy spy3; Lines lines3;
  spy3.onInfo = [](const std::string& p) {
    return p.size() > 16 && p.compare(p.size() - 16, 16, "GC58545542.asset") == 0 ? Entry{Entry::File, placeholderBytes} : Entry{Entry::Error, -1};
  };
  Result r3 = apply(spy3, {g.root()}, artSource(), lines3.log(), never());
  CHECK(get(g.folder("58545542_00000001") / "GC58545542.asset") == grown && r3.wrote == 0 && spy3.writes == 0);
}

static void testNothingToDo(const fs::path& where) {
  Tree t(where, "nada");
  fs::remove_all(t.games);  // Aurora sem Data/GameData
  put(t.aurora / "Aurora.xex", pattern(10, 1));
  auto before = snapshot(t.base);
  Spy spy; Lines lines;
  Result r = apply(spy, {t.root(), (t.base / "nao-existe").string()}, artSource(), lines.log(), never());
  CHECK(r.roots == 0 && r.folders == 0 && r.wrote == 0 && spy.writes == 0 && changed(before, snapshot(t.base)).empty());  // não cria pasta nenhuma
  // GameData vazio e GameData só com pastas de outros títulos
  fs::create_directories(t.games);
  Result r3 = apply(spy, {t.root()}, artSource(), lines.log(), never());
  CHECK(r3.roots == 1 && r3.folders == 0 && spy.writes == 0);
}

// O .tmp vai para o disco (fsync no próprio arquivo, antes de fechar) e só então é trocado: cair a energia logo depois da troca
// não pode deixar o nome final com o conteúdo pela metade, que o app nunca mais consertaria (não tem 2048 bytes).
static void testFlush(const fs::path& where) {
  {
    Tree t(where, "flush");
    t.placeholders("58545542_00000001");
    Spy spy; Lines lines;
    spy.onRename = [](const std::string& to) { diskEvent("rename " + to); return 0; };
    { std::lock_guard<std::mutex> lock(diskMutex); diskEvents.clear(); }
    Result r = apply(spy, {t.root()}, artSource(), lines.log(), never());
    CHECK(r.wrote == 3 && r.failed == 0);
    const fs::path folder = fs::weakly_canonical(t.folder("58545542_00000001"));
    std::lock_guard<std::mutex> lock(diskMutex);
    for (const char* kind : kinds) {
      const std::string file = (folder / kind).string();
      auto synced = std::find(diskEvents.begin(), diskEvents.end(), "fsync " + file + ".tmp");
      auto renamed = std::find(diskEvents.begin(), diskEvents.end(), "rename " + (t.folder("58545542_00000001") / kind).string());
      CHECK(synced != diskEvents.end() && renamed != diskEvents.end() && synced < renamed);  // o .tmp foi para o disco antes da troca
    }
  }
  // o flush falha (pendrive com erro): não troca, o .tmp some, o placeholder fica e o log diz o erro; as outras seguem
  {
    Tree t(where, "flush-falha");
    t.placeholders("58545542_00000001");
    Spy spy; Lines lines;
    { std::lock_guard<std::mutex> lock(diskMutex); fsyncFailures = 1; }
    Result r = apply(spy, {t.root()}, artSource(), lines.log(), never());
    { std::lock_guard<std::mutex> lock(diskMutex); fsyncFailures = 0; }
    CHECK(r.failed == 1 && r.wrote == 2 && spy.renames == 2);
    CHECK(get(t.folder("58545542_00000001") / "GC58545542.asset") == placeholder && !fs::exists(t.folder("58545542_00000001") / "GC58545542.asset.tmp"));
    CHECK(lines.matching("GC58545542.asset: erro 5 gravando ao lado") == 1);
  }
}

static void testFaults(const fs::path& where) {
  // gravação ao lado falha no meio: o placeholder continua, o .tmp some, as outras pastas seguem
  {
    Tree t(where, "falha-escrita");
    t.placeholders("58545542_00000001"); t.placeholders("58545542_00000002");
    Spy spy; spy.partialBytes = 3000;
    spy.onWrite = [](const std::string& p, int) { return p.find("58545542_00000001/BK58545542") != std::string::npos ? ENOSPC : 0; };
    Lines lines;
    Result r = apply(spy, {t.root()}, artSource(), lines.log(), never());
    CHECK(get(t.folder("58545542_00000001") / "BK58545542.asset") == placeholder);
    CHECK(get(t.folder("58545542_00000001") / "GC58545542.asset") == art[0] && get(t.folder("58545542_00000002") / "BK58545542.asset") == art[1]);
    CHECK(!fs::exists(t.folder("58545542_00000001") / "BK58545542.asset.tmp") && r.failed == 1 && r.wrote == 5);
    CHECK(lines.matching("erro 28") == 1 && lines.matching("BK=falhou") == 1);
  }
  // troca falha
  {
    Tree t(where, "falha-troca");
    t.placeholders("58545542_00000001");
    Spy spy; spy.onRename = [](const std::string& to) { return to.find("/GL58545542.asset") != std::string::npos ? EACCES : 0; };
    Lines lines;
    Result r = apply(spy, {t.root()}, artSource(), lines.log(), never());
    CHECK(get(t.folder("58545542_00000001") / "GL58545542.asset") == placeholder && !fs::exists(t.folder("58545542_00000001") / "GL58545542.asset.tmp"));
    CHECK(r.failed == 1 && r.wrote == 2 && lines.matching("erro 13") == 1);
  }
  // conferência depois de gravar falha: o arquivo gravado sai (o Aurora refaz o placeholder) e conta como falha
  {
    Tree t(where, "falha-conferencia");
    t.placeholders("58545542_00000001");
    Spy spy; spy.sameResult = [](const std::string& p) { return p.find("/BK58545542.asset") == std::string::npos; };
    Lines lines;
    Result r = apply(spy, {t.root()}, artSource(), lines.log(), never());
    CHECK(!fs::exists(t.folder("58545542_00000001") / "BK58545542.asset") && r.failed == 1 && r.wrote == 2 && lines.matching("a conferencia depois") == 1);
    Spy healthy; Result next = apply(healthy, {t.root()}, artSource(), lines.log(), never());  // na próxima execução o que sobrou ausente entra de novo
    CHECK(next.wrote == 1 && next.kept == 2 && get(t.folder("58545542_00000001") / "BK58545542.asset") == art[1]);
  }
  // o arquivo virou arte de verdade enquanto gravávamos: fica como está
  {
    Tree t(where, "mudou-no-meio");
    t.placeholders("58545542_00000001", true, false, false);
    put(t.folder("58545542_00000001") / "BK58545542.asset", realArt); put(t.folder("58545542_00000001") / "GL58545542.asset", realArt);
    Spy spy;
    spy.afterWrite = [&](const std::string&) { put(t.folder("58545542_00000001") / "GC58545542.asset", realArt); };
    Lines lines;
    Result r = apply(spy, {t.root()}, artSource(), lines.log(), never());
    CHECK(get(t.folder("58545542_00000001") / "GC58545542.asset") == realArt && r.wrote == 0 && r.kept == 3 && spy.renames == 0 && spy.writes == 1);
    CHECK(!fs::exists(t.folder("58545542_00000001") / "GC58545542.asset.tmp"));
  }
  // virou outro arquivo de 2048 bytes enquanto gravávamos: a re-conferência olha o conteúdo, não só o tamanho
  {
    Tree t(where, "mudou-no-meio-2048");
    t.placeholders("58545542_00000001", true, false, false);
    put(t.folder("58545542_00000001") / "BK58545542.asset", realArt); put(t.folder("58545542_00000001") / "GL58545542.asset", realArt);
    static const Bytes letters(2048, 'X');
    Spy spy;
    spy.afterWrite = [&](const std::string&) { put(t.folder("58545542_00000001") / "GC58545542.asset", letters); };
    Lines lines;
    Result r = apply(spy, {t.root()}, artSource(), lines.log(), never());
    CHECK(get(t.folder("58545542_00000001") / "GC58545542.asset") == letters && r.wrote == 0 && r.kept == 3 && spy.renames == 0 && spy.writes == 1);
    CHECK(!fs::exists(t.folder("58545542_00000001") / "GC58545542.asset.tmp"));
  }
  // não dá para ler o estado do arquivo: não se grava às cegas
  {
    Tree t(where, "estado-ilegivel");
    t.placeholders("58545542_00000001");
    Spy spy;
    spy.onInfo = [](const std::string& p) { return p.find("GC58545542.asset") != std::string::npos && p.find(".tmp") == std::string::npos ? Entry{Entry::Error, 0} : Entry{Entry::Error, -1}; };
    Lines lines;
    Result r = apply(spy, {t.root()}, artSource(), lines.log(), never());
    CHECK(get(t.folder("58545542_00000001") / "GC58545542.asset") == placeholder && r.failed == 1 && r.wrote == 2);
  }
  // arte inválida: sem fonte, fonte vazia ou com 2048 bytes (seria trocada de novo a cada execução)
  {
    Tree t(where, "arte-invalida");
    t.placeholders("58545542_00000001");
    Spy spy; Lines lines;
    Result none = apply(spy, {t.root()}, [](int) -> const Bytes* { return nullptr; }, lines.log(), never());
    static const Bytes exactly = pattern(2048, 4);
    Result exact = apply(spy, {t.root()}, [](int) { return &exactly; }, lines.log(), never());
    static const Bytes tiny = pattern(100, 4);
    Result small = apply(spy, {t.root()}, [](int) { return &tiny; }, lines.log(), never());
    CHECK(none.wrote == 0 && exact.wrote == 0 && small.wrote == 0 && spy.writes == 0 && none.failed == 3 && exact.failed == 3);
    CHECK(get(t.folder("58545542_00000001") / "GC58545542.asset") == placeholder);
  }
  // sobra de uma queda anterior: o .tmp velho some e o arquivo certo entra
  {
    Tree t(where, "tmp-velho");
    t.placeholders("58545542_00000001");
    put(t.folder("58545542_00000001") / "GC58545542.asset.tmp", pattern(777, 9));
    Spy spy; Lines lines;
    Result r = apply(spy, {t.root()}, artSource(), lines.log(), never());
    CHECK(r.wrote == 3 && get(t.folder("58545542_00000001") / "GC58545542.asset") == art[0] && !fs::exists(t.folder("58545542_00000001") / "GC58545542.asset.tmp"));
  }
  // um .tmp que é link para fora: o link sai, o alvo fica
  {
    Tree t(where, "tmp-link");
    t.placeholders("58545542_00000001", true, false, false);
    put(t.base / "fora.txt", pattern(500, 6, false));
    fs::create_symlink(t.base / "fora.txt", t.folder("58545542_00000001") / "GC58545542.asset.tmp");
    Spy spy; Lines lines;
    Result r = apply(spy, {t.root()}, artSource(), lines.log(), never());
    CHECK(r.wrote == 3 && get(t.base / "fora.txt") == pattern(500, 6, false) && get(t.folder("58545542_00000001") / "GC58545542.asset") == art[0]);
  }
  // pasta sem permissão (somente leitura): falha registrada, o resto segue; o teste volta a permissão para limpar
  if (geteuid() != 0) {
    Tree t(where, "sem-permissao");
    t.placeholders("58545542_00000001"); t.placeholders("58545542_00000002");
    fs::permissions(t.folder("58545542_00000001"), fs::perms::owner_read | fs::perms::owner_exec);
    Spy spy; Lines lines;
    Result r = apply(spy, {t.root()}, artSource(), lines.log(), never());
    fs::permissions(t.folder("58545542_00000001"), fs::perms::owner_all);
    CHECK(r.failed == 3 && r.wrote == 3 && get(t.folder("58545542_00000001") / "GC58545542.asset") == placeholder);
    CHECK(get(t.folder("58545542_00000002") / "GC58545542.asset") == art[0] && !fs::exists(t.folder("58545542_00000001") / "GC58545542.asset.tmp"));
  }
  // arquivo travado (aberto por outro sem compartilhar) não existe no Linux; o equivalente: a troca recusa com EBUSY e o placeholder fica
  {
    Tree t(where, "arquivo-travado");
    t.placeholders("58545542_00000001");
    Spy spy; spy.onRename = [](const std::string&) { return EBUSY; };
    Lines lines;
    Result r = apply(spy, {t.root()}, artSource(), lines.log(), never());
    CHECK(r.wrote == 0 && r.failed == 3 && get(t.folder("58545542_00000001") / "BK58545542.asset") == placeholder && lines.matching("erro 16") == 3);
  }
  // parada pedida no meio da gravação: o .tmp some, o placeholder fica, nada de erro
  {
    Tree t(where, "parada");
    t.placeholders("58545542_00000001"); t.placeholders("58545542_00000002");
    std::atomic<bool> stop{false};
    Spy spy; spy.onWrite = [&](const std::string&, int n) { if (n == 2) { stop = true; return ECANCELED; } return 0; };
    spy.partialBytes = 1000;
    Lines lines;
    Result r = apply(spy, {t.root()}, artSource(), lines.log(), [&] { return stop.load(); });
    CHECK(r.stopped && r.failed == 0 && r.wrote == 1 && spy.writes == 2);
    for (const auto& e : fs::recursive_directory_iterator(t.base)) CHECK(e.path().extension() != ".tmp");
    CHECK(get(t.folder("58545542_00000001") / "BK58545542.asset") == placeholder && get(t.folder("58545542_00000002") / "GC58545542.asset") == placeholder);
  }
  // listar falha: sem entrar em lugar nenhum
  {
    Tree t(where, "lista-falha");
    t.placeholders("58545542_00000001");
    Spy spy; spy.onList = [](const std::string&, bool& ok) { ok = false; return std::vector<std::string>{}; };
    Lines lines;
    Result r = apply(spy, {t.root()}, artSource(), lines.log(), never());
    CHECK(r.roots == 0 && spy.writes == 0 && get(t.folder("58545542_00000001") / "GC58545542.asset") == placeholder);
  }
}

static void testEmbedded(const fs::path& where) {
  const fs::path dir = AURORA_ART_DIR;
  Embedded embedded;
  for (int kind = 0; kind < kindCount; ++kind) {
    const auto* got = embedded(kind);
    Bytes expected = get(dir / kinds[kind]);
    CHECK(got && !expected.empty() && *got == expected);  // o .asset commitado, byte a byte, depois de ir e voltar pelo zlib embutido
    CHECK(got && got->size() > (size_t)placeholderBytes && !std::memcmp(got->data(), "RXEA", 4));
  }
  CHECK(embedded(0)->size() == 657408 && embedded(1)->size() == 985088 && embedded(2)->size() == 83968);  // os tamanhos que o Aurora baixa
  // dados estragados: zlib cortado, um byte trocado no meio, hash errado, tamanho absurdo, cabeçalho errado: nada passa
  static Bytes packed; static uint32_t hash; static size_t size;
  {
    size_t pk = 0; uint32_t h = 0; size_t sz = 0;
    const unsigned char* p = tube360_aurora_art("GL58545542.asset", &pk, &sz, &h);
    packed.assign(p, p + pk); hash = h; size = sz;
  }
  static int mode;
  static Bytes mutated;
  auto lookup = [](const char*, size_t* pk, size_t* sz, uint32_t* h) -> const unsigned char* {
    mutated = packed; *sz = size; *h = hash;
    if (mode == 1) mutated.resize(mutated.size() / 2);
    if (mode == 2) mutated[mutated.size() / 2] ^= 0x10;
    if (mode == 3) *h ^= 1;
    if (mode == 4) *sz = 64 * 1024 * 1024;
    if (mode == 5) *sz = 2048;
    if (mode == 6) *sz = size - 1;
    *pk = mutated.size();
    return mutated.data();
  };
  for (mode = 1; mode <= 6; ++mode) { Embedded broken; broken.lookup = lookup; CHECK(broken(0) == nullptr && broken(1) == nullptr); }
  mode = 0; { Embedded fine; fine.lookup = lookup; CHECK(fine(2) != nullptr && *fine(2) == get(dir / kinds[2])); }
  { Embedded none; none.lookup = nullptr; CHECK(none(0) == nullptr && none(7) == nullptr && none(-1) == nullptr); }

  // a arte de verdade numa árvore falsa: sai igual aos .asset commitados
  Tree t(where, "arte-real");
  t.placeholders("58545542_00000001"); t.placeholders("58545542_00000002", false, true, true);
  put(t.folder("58545542_00000002") / "GC58545542.asset", realArt);
  Spy spy; Lines lines;
  auto shared = std::make_shared<Embedded>();
  Result r = apply(spy, {t.root()}, [shared](int k) { return (*shared)(k); }, lines.log(), never());
  CHECK(r.wrote == 5 && r.failed == 0);
  CHECK(get(t.folder("58545542_00000001") / "GC58545542.asset") == get(dir / kinds[0]) && get(t.folder("58545542_00000002") / "BK58545542.asset") == get(dir / kinds[1]));
  CHECK(get(t.folder("58545542_00000001") / "GL58545542.asset") == get(dir / kinds[2]));
}

static bool waitFor(const std::function<bool()>& done, int ms) {
  for (int waited = 0; waited < ms; waited += 5) { if (done()) return true; std::this_thread::sleep_for(std::chrono::milliseconds(5)); }
  return done();
}
static double seconds(std::chrono::steady_clock::time_point since) { return std::chrono::duration<double>(std::chrono::steady_clock::now() - since).count(); }

// A thread de fundo: termina, não prende a saída do app, sobrevive a exceção e a gravação travada.
static void testRunner(const fs::path& where) {
  SDL_Init(0);
  // roda e termina
  {
    Tree t(where, "runner");
    t.placeholders("58545542_00000001");
    auto spy = std::make_shared<Spy>(); Lines lines;
    Runner::Config c; c.files = spy; c.source = artSource(); c.log = lines.log(); c.delayMs = 0;
    c.roots = [&](Files&) { return std::vector<std::string>{t.root()}; };
    Runner runner(std::move(c));
    CHECK(waitFor([&] { return runner.finished(); }, 5000));
    CHECK(runner.result().wrote == 3 && get(t.folder("58545542_00000001") / "GC58545542.asset") == art[0]);
    runner.stop(); runner.stop();  // pode ser chamado de novo (o app para antes do SDL_Quit e o destrutor chama outra vez)
    CHECK(runner.finished() && runner.result().wrote == 3);
    CHECK(lines.matching("raizes com GameData=1 pastas=1 gravou=3 manteve=0 falhou=0") == 1);
  }
  // sair durante a espera inicial: volta logo e não grava nada
  {
    Tree t(where, "runner-espera");
    t.placeholders("58545542_00000001");
    auto spy = std::make_shared<Spy>(); Lines lines;
    Runner::Config c; c.files = spy; c.source = artSource(); c.log = lines.log(); c.delayMs = 60000;
    c.roots = [&](Files&) { return std::vector<std::string>{t.root()}; };
    auto start = std::chrono::steady_clock::now();
    { Runner runner(std::move(c)); std::this_thread::sleep_for(std::chrono::milliseconds(120)); }
    CHECK(seconds(start) < 2.0 && spy->writes == 0 && get(t.folder("58545542_00000001") / "GC58545542.asset") == placeholder && lines.all.empty());
  }
  // gravação travada no pendrive: a saída do app espera pouco e solta a thread; ao destravar, ela para sem gravar mais nada
  {
    Tree t(where, "runner-travado");
    t.placeholders("58545542_00000001");
    struct Hung : Spy {
      std::mutex m; std::condition_variable cv; bool entered = false, release = false;
      int write(const std::string& path, const unsigned char* data, size_t size, const Stop& stop) override {
        { std::unique_lock<std::mutex> lock(m); entered = true; cv.notify_all(); cv.wait(lock, [&] { return release; }); }
        return Spy::write(path, data, size, stop);
      }
    };
    auto hung = std::make_shared<Hung>(); Lines lines;
    Runner::Config c; c.files = hung; c.source = artSource(); c.log = lines.log(); c.delayMs = 0; c.exitWaitMs = 200;
    c.roots = [&](Files&) { return std::vector<std::string>{t.root()}; };
    std::chrono::steady_clock::time_point start;
    {
      Runner runner(std::move(c));
      { std::unique_lock<std::mutex> lock(hung->m); hung->cv.wait_for(lock, std::chrono::seconds(5), [&] { return hung->entered; }); }
      CHECK(hung->entered);
      start = std::chrono::steady_clock::now();
    }  // destrutor com a thread presa
    double leave = seconds(start);
    CHECK(leave < 1.5);
    { std::lock_guard<std::mutex> lock(hung->m); hung->release = true; }
    hung->cv.notify_all();
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    CHECK(lines.matching("raizes") == 0);  // depois da saída ela não escreve mais no log
    CHECK(get(t.folder("58545542_00000001") / "BK58545542.asset") == placeholder);  // parou antes de trocar o próximo
  }
  // a arte descomprimida (até 1,7 MB no console) não fica presa até o app fechar: o trabalho é um só, a fonte sai junto
  {
    Tree t(where, "runner-memoria");
    t.placeholders("58545542_00000001");
    auto token = std::make_shared<int>(0);
    std::weak_ptr<int> alive = token;
    auto spy = std::make_shared<Spy>(); Lines lines;
    Runner::Config c; c.files = spy; c.log = lines.log(); c.delayMs = 0;
    c.source = [token](int kind) { return &art[kind]; };
    token.reset();
    c.roots = [&](Files&) { return std::vector<std::string>{t.root()}; };
    Runner runner(std::move(c));
    CHECK(waitFor([&] { return runner.finished(); }, 5000) && runner.result().wrote == 3);
    CHECK(alive.expired());
  }
  // exceção dentro da thread: o app segue, a thread termina
  {
    Tree t(where, "runner-excecao");
    auto spy = std::make_shared<Spy>(); Lines lines;
    spy->onList = [](const std::string&, bool&) -> std::vector<std::string> { throw std::runtime_error("boom"); };
    Runner::Config c; c.files = spy; c.log = lines.log(); c.delayMs = 0;
    c.roots = [&](Files&) { return std::vector<std::string>{t.root()}; };
    auto token = std::make_shared<int>(0);
    std::weak_ptr<int> alive = token;
    c.source = [token](int kind) { return &art[kind]; };
    token.reset();
    Runner runner(std::move(c));
    CHECK(waitFor([&] { return runner.finished(); }, 5000) && lines.matching("excecao interrompeu") == 1);
    CHECK(alive.expired());  // a fonte sai também quando a thread termina por exceção
  }
  // no-aurora-art.txt ao lado do app: nada é procurado nem gravado
  {
    Tree t(where, "runner-desligado");
    t.placeholders("58545542_00000001");
    fs::create_directories(t.base / "app");
    put(t.base / "app/no-aurora-art.txt", Bytes{});
    setenv("XT_AURORA_ROOT", t.root().c_str(), 1);
    setenv("XT_AURORA_DELAY_MS", "0", 1);
    Lines off;
    { Runner runner((t.base / "app").string() + "/", off.log()); waitFor([&] { return runner.finished(); }, 2000); CHECK(runner.finished() && runner.result().roots == 0); }
    CHECK(get(t.folder("58545542_00000001") / "GC58545542.asset") == placeholder && off.matching("desligado") == 1);
    fs::remove(t.base / "app/no-aurora-art.txt");
    Lines on;
    { Runner runner((t.base / "app").string() + "/", on.log()); CHECK(waitFor([&] { return runner.finished(); }, 5000)); CHECK(runner.result().wrote == 3); }
    CHECK(get(t.folder("58545542_00000001") / "GC58545542.asset") == get(fs::path(AURORA_ART_DIR) / kinds[0]));  // com a arte embutida de verdade
    unsetenv("XT_AURORA_ROOT"); unsetenv("XT_AURORA_DELAY_MS");
  }
}

int main(int argc, char** argv) {
  fs::path where = argc > 1 ? fs::path(argv[1]) : fs::temp_directory_path();
  where = fs::absolute(where) / ("aurora-art-test-" + std::to_string(getpid()));
  fs::create_directories(where);
  testPosix(where); testNames(); testIni(); testRoots(where); testTree(where); testNothingToDo(where); testPlaceholderLook(where); testFlush(where); testFaults(where); testEmbedded(where); testRunner(where);
  fs::remove_all(where);
  std::printf("%s: %d verificacoes, %d falhas\n", fails ? "FALHOU" : "OK", checks, fails);
  return fails ? 1 : 0;
}
