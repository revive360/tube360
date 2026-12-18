// Classificação das falhas da conta por TIPO (relógio, TLS, DNS, sem rede, 5xx/429) e rede que volta, com o ConsoleAccount de produção.
#include "yt/console_account.hpp"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <unistd.h>
using yt::string;
struct Net : yt::Transport {
  yt::Failure failure = yt::Failure::NONE; int status = 0, sends = 0; string error;
  yt::Response request(const string& url, const string& body = {}, bool form = false) override { yt::Request r; r.url = url; r.body = body; r.form = form; return send(r); }
  yt::Response send(const yt::Request& r) override { yt::Response x; if (r.update) return x; ++sends; x.failure = failure; x.error = error; x.status = status; return x; }
};
static string account(Net& n, long expires, const char* dir, long wall = 1000) {
  string path = string(dir) + "/acct.json";
  { std::ofstream f(path); f << "{\"access_token\":\"fake-a\",\"refresh_token\":\"fake-r\",\"expires_at\":" << expires << ",\"client\":{\"client_id\":\"c\",\"client_secret\":\"s\"}}"; }
  yt::ConsoleAccount a(n, path);
  return a.request("/api/feed?kind=home&offset=0&fresh=0&lang=en", wall, 10).error;
}
int main(int argc, char** argv) {
  assert(argc == 2);
  for (long expires : {5000L, 900L}) {  // token válido e vencido (o caso normal do console)
    const char* which = expires > 1000 ? "valido" : "vencido";
    struct Case { yt::Failure f; int status; const char* error; const char* want; } cases[] = {
      {yt::Failure::TLS_DATE, 0, "tls_certificate_date", "clock"},   // relógio errado: certificado ainda não válido (adiantado) ou vencido (atrasado)
      {yt::Failure::TLS, 0, "tls_peer_verification", "tls"},
      {yt::Failure::DNS, 0, "Couldn't resolve host", "dns"},
      {yt::Failure::NETWORK, 0, "Couldn't connect to server", "offline"},
      {yt::Failure::NONE, 503, "", "unavailable"},
      {yt::Failure::NONE, 429, "", "unavailable"},
    };
    for (auto& c : cases) {
      Net n; n.failure = c.f; n.status = c.status; n.error = c.error;
      string got = account(n, expires, argv[1]);
      std::printf("token %s, %s -> \"%s\"\n", which, c.error[0] ? c.error : (c.status == 503 ? "HTTP 503" : "HTTP 429"), got.c_str());
      assert(got == c.want);
    }
  }
  // Rede volta: com o token vencido e a rede fora, o próximo pedido (5 s depois) VAI à rede, em vez de repetir "offline" por 30 s.
  {
    Net n; n.failure = yt::Failure::NETWORK; n.error = "Couldn't connect to server";
    string path = string(argv[1]) + "/back.json";
    { std::ofstream f(path); f << "{\"access_token\":\"fake-a\",\"refresh_token\":\"fake-r\",\"expires_at\":900,\"client\":{\"client_id\":\"c\",\"client_secret\":\"s\"}}"; }
    yt::ConsoleAccount a(n, path);
    assert(a.request("/api/feed?kind=home&offset=0&fresh=1&lang=en", 1000, 10).error == "offline");
    int before = n.sends; n.failure = yt::Failure::NONE; n.error = ""; n.status = 503;
    auto r = a.request("/api/feed?kind=home&offset=0&fresh=1&lang=en", 1005, 15);
    std::printf("rede voltou (503) 5 s depois: error=\"%s\", pedidos novos=%d\n", r.error.c_str(), n.sends - before);
    assert(n.sends > before && r.error == "unavailable");
  }
  std::puts("PASS account classify");
  return 0;
}
