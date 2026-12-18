#!/usr/bin/env python3
"""GuideWatch real (client/src/guide_watch.hpp) com leituras simuladas de XN_SYS_UI; o laço do app o chama depois do batimento e registra "desconhecido" no display do kernel."""
from pathlib import Path
import re
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
probe = r'''
#include "guide_watch.hpp"
#include <cassert>
#include <cstdio>
#include <vector>
#include <string>
int main() {
    GuideWatch watch; std::vector<std::string> log; bool ui = false; unsigned reads = 0;
    auto read = [&] { ++reads; return ui; };
    auto report = [&](bool open) { log.push_back(open ? "open" : "closed"); };
    watch.sample(0, read, report);                    // primeira leitura só marca o ponto de partida
    assert(log.empty() && reads == 1);
    ui = true; watch.sample(100, read, report);       // antes de 250 ms não lê de novo
    assert(reads == 1 && log.empty());
    watch.sample(250, read, report);                  // XN_SYS_UI = 1: o Guide abriu
    assert(log.size() == 1 && log[0] == "open" && reads == 2);
    watch.sample(500, read, report); watch.sample(750, read, report);
    assert(log.size() == 1);                          // continua aberto, sem repetir a linha
    ui = false; watch.sample(1000, read, report);     // XN_SYS_UI = 0
    assert(log.size() == 2 && log[1] == "closed");
    watch.sample(1250, read, report);
    assert(log.size() == 2);
    ui = true; watch.sample(1500, read, report); ui = false; watch.sample(1750, read, report);
    assert(log.size() == 4 && log[2] == "open" && log[3] == "closed");   // abre e fecha de novo
    GuideWatch started; log.clear(); ui = true;       // Guide já aberto na primeira leitura: registra
    started.sample(0, read, report);
    assert(log.size() == 1 && log[0] == "open");
    std::puts("PASS GuideWatch: primes, rate-limits, reports each open/close once, reports a Guide already open at the first read");
}
'''
source = (ROOT / 'client/src/main.cpp').read_text()
loop = re.search(r'while \(!guideWatch\.exitReady\(quitGate, quit, SDL_GetTicks\(\), guideHoldsExit, guideGaveUp\)\) \{', source)
assert loop, 'FAIL main: render loop not found'
body = source[loop.end():]
beat = re.search(r'boot_session_heartbeat\(\);\s*#ifdef __XSDK__\s*guideWatch\.sample\(now,\[\]\{return xsdk_system_ui_open\(\);\}', body)
assert beat and 'GuideWatch guideWatch;' in source[:loop.start()], 'FAIL main: the render loop must sample the Guide right after the heartbeat, on the console build only'
assert 'guideWatch.exitReady(shutdownGate, true, now, guideHoldsExit, guideGaveUp)' in source, 'FAIL main: the shutdown timer must go through the capped Guide gate'
print('PASS main samples the Guide (XN_SYS_UI) after the heartbeat, inside __XSDK__', flush=True)
# No display do kernel o sinal não foi verificado: o app diz que o XN_SYS_UI ainda não foi confirmado uma vez, antes do laço, em vez de calar.
unknown = re.search(r'if \(tube360_display_kernel\) LOG\("guide: display do kernel', source[:loop.start()])
assert unknown, 'FAIL main: the kernel display mode must log guide: display do kernel before the render loop'
print('PASS main logs guide: display do kernel before the loop when the display is the kernel one', flush=True)
with tempfile.TemporaryDirectory(prefix='tube360-guide-watch-') as temporary:
    base = Path(temporary)
    (base / 'probe.cpp').write_text(probe)
    subprocess.run(['c++', '-std=c++17', '-Wall', '-Werror', '-I' + str(ROOT / 'client/src'), str(base / 'probe.cpp'), '-o', str(base / 'probe')], check=True)
    subprocess.run([str(base / 'probe')], check=True, timeout=10)
