// Saída do parse de cada .json de resposta do YouTube (uma linha por item): compare.py roda isto com o core da base e com o atual e faz diff.
#include "yt/catalog.hpp"
#include <fstream>
#include <iostream>
#include <sstream>
using namespace yt::catalog;
int main(int argc, char** argv) {
  for (int i = 1; i < argc; ++i) {
    std::ifstream f(argv[i]); std::stringstream s; s << f.rdbuf();
    J data; if (!parse(s.str(), data)) { std::cout << argv[i] << " (nao e JSON de resposta)\n"; continue; }
    for (bool music : {false, true}) {
      Page p = decode(data, music);
      std::cout << argv[i] << " music=" << music << " err=" << p.error << " title=" << p.title << " sub=" << p.subtitle << " n=" << p.items.size() << "\n";
      for (const auto& it : p.items)
        std::cout << "  " << it.type << "|" << it.id << "|" << it.title << "|ch=" << it.channel << "|v=" << it.views << "|d=" << it.date << "|m=" << membershipWire(it.members)
                  << "|s=" << it.shortForm << "|ok=" << it.verified << "|dur=" << it.duration << "|desc=" << it.description << "\n";
    }
  }
}
