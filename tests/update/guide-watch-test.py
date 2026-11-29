#!/usr/bin/env python3
"""GuideWatch real (client/src/guide_watch.hpp) com leituras simuladas de system_frames; e o laço do app o chama depois do batimento."""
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
    GuideWatch watch; std::vector<std::string> log; uint32_t frames = 100; unsigned reads = 0;
    auto read = [&] { ++reads; return frames; };
    auto report = [&](bool open, uint32_t value) { log.push_back(open ? "open " + std::to_string(value) : "closed"); };
    watch.sample(0, read, report);                    // primeira leitura só marca o ponto de partida
    assert(log.empty() && reads == 1);
    watch.sample(100, read, report);                  // antes de 250 ms não lê de novo
    assert(reads == 1);
    watch.sample(250, read, report); watch.sample(500, read, report);
    assert(log.empty() && reads == 3);                // contador parado: Guide fechado
    frames += 4; watch.sample(750, read, report);     // o XAM começou a desenhar por baixo do Guide
    assert(log.size() == 1 && log[0] == "open 104");
    frames += 4; watch.sample(1000, read, report);    // continua aberto, sem repetir a linha
    assert(log.size() == 1);
    watch.sample(1250, read, report);                 // parado há 250 ms: ainda não fecha
    assert(log.size() == 1);
    watch.sample(1750, read, report);                 // parado há 750 ms: fechou
    assert(log.size() == 2 && log[1] == "closed");
    watch.sample(2000, read, report); watch.sample(2250, read, report);
    assert(log.size() == 2);
    frames = 0xfffffffeu; watch.sample(2500, read, report);
    assert(log.size() == 3 && log[2] == "open 4294967294");
    frames = 3; watch.sample(2750, read, report);      // contador de 32 bits dando a volta continua contando como movimento
    assert(log.size() == 3);
    watch.sample(3000, read, report); watch.sample(3500, read, report);
    assert(log.size() == 4 && log[3] == "closed");
    std::puts("PASS GuideWatch: primes, rate-limits, opens once, closes after 600 ms still, treats a 32-bit wrap as movement");
}
'''
source = (ROOT / 'client/src/main.cpp').read_text()
loop = re.search(r'while \(!quit\) \{', source)
assert loop, 'FAIL main: render loop not found'
body = source[loop.end():]
beat = re.search(r'boot_session_heartbeat\(\);\s*#ifdef __XSDK__\s*guideWatch\.sample\(now,\[\]\{XsdkPresentStats stats\{\};xsdk_present_stats\(&stats\);return stats\.system_frames;\}', body)
assert beat and 'GuideWatch guideWatch;' in source[:loop.start()], 'FAIL main: the render loop must sample the Guide right after the heartbeat, on the console build only'
print('PASS main samples the Guide after the heartbeat, inside __XSDK__', flush=True)
with tempfile.TemporaryDirectory(prefix='tube360-guide-watch-') as temporary:
    base = Path(temporary)
    (base / 'probe.cpp').write_text(probe)
    subprocess.run(['c++', '-std=c++17', '-Wall', '-Werror', '-I' + str(ROOT / 'client/src'), str(base / 'probe.cpp'), '-o', str(base / 'probe')], check=True)
    subprocess.run([str(base / 'probe')], check=True, timeout=10)
