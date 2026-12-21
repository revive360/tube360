#!/usr/bin/env python3
"""Entrada do XAM autodiagnosticada (Frente X, rodada 0.4.5): compila tests/input/input_xam_test.cpp contra uma fila do XAM FALSA (o XAM real só
roda no console) e depois roda MUTANTES de input_xam.hpp: cada um quebra um comportamento e o teste TEM de falhar.
uso: run.py [raiz da árvore]"""
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else Path(__file__).resolve().parents[2]
SRC = ROOT / 'client/src'
WORK = Path(tempfile.mkdtemp(prefix='tube360-input-'))


def build_run(src_dir, out):
    subprocess.run(['g++', '-std=c++20', '-Wall', '-Werror', '-I' + str(src_dir), str(ROOT / 'tests/input/input_xam_test.cpp'), '-o', str(out)], check=True)
    r = subprocess.run([str(out)], capture_output=True, text=True)
    return r.returncode, r.stdout + r.stderr


code, out = build_run(SRC, WORK / 'input_test')
print(out.strip())
assert code == 0 and 'input: ok' in out, 'input_xam_test falhou'

H = 'input_xam.hpp'
MUTANTS = [
    ('a ordem de tentativa vira ao contrario (a C leva antes da A)', "    {'A', \"A\", 0xFF, 0x400000FF, 1},", "    {'C', \"C\", 0xFF, 0x40000001, 1},\n    {'A', \"A\", 0xFF, 0x400000FF, 1},"),
    ('entra a flag 0x40000000 sozinha', "    {'F', \"F\", 0x00, 0x00000001, 2},", "    {'F', \"F\", 0x00, 0x40000000, 2},"),
    ('o B vai para a camada 1', "    {'B', \"B\", 0x00, 0x400000FF, 2},", "    {'B', \"B\", 0x00, 0x400000FF, 1},"),
    ('a camada 2 abre sem esperar a calma', "    if (nowMs - lastKeyMs_ < QUIET_MS) return false;\n", ""),
    ('a calma não volta a cada tecla', "++keys; ++delivered_[i]; lastKeyMs_ = nowMs;", "++keys; ++delivered_[i];"),
    ('varias variantes novas por quadro', "if (!open(i) || (!tried_[i] && freshUsed_)) continue;", "if (!open(i)) continue;"),
    ('a variante escolhida nunca é presa', 'chosen = (int)i; hardRun_ = 0;', 'hardRun_ = 0;'),
    ('a procura para na 1a variante vazia', 'for (size_t i = 0; i < NV && chosen < 0; ++i) {', 'for (size_t i = 0; i < 1 && chosen < 0; ++i) {'),
    ('a fila vazia da escolhida conta como erro', 'if (r == EMPTY || r == NOT_CONNECTED) hardRun_ = 0; else {', 'if (false) hardRun_ = 0; else {'),
    ('a escolhida nunca é solta', 'if (hardRun_ >= DEAD_AFTER) {', 'if (false) {'),
    ('a reserva some', '        drain(rr_, pull, out, padBusy, budget);\n        break;', '        break;'),
    ('a reserva entra na camada 2', ' || VARIANTS[rr_].layer != 1 || skipped_[rr_]', ' || skipped_[rr_]'),
    ('nada é logado antes da chamada', 'if (fresh) { tried_[i] = true; freshUsed_ = true; if (before) before(v); }', 'if (fresh) { tried_[i] = true; freshUsed_ = true; }'),
    ('o marcador nunca é apagado', 'if (fresh && after) after(v);', ''),
    ('o marcador é escrito em toda chamada (HD por quadro)', 'const bool fresh = !tried_[i];', 'const bool fresh = true;'),
    ('a variante que travou não é pulada', 'if (n == VARIANTS[i].name && !skipped_[i]) {', 'if (n == VARIANTS[i].name && !skipped_[i] && n.empty()) {'),
    ('a variante que travou volta na 3a abertura (lista não grava)', 'names.push_back(stuck[0]);\n      if (FILE* f', 'names.push_back(stuck[0]);\n      if (false) if (FILE* f'),
    ('o marcador consumido continua no HD', '    std::remove((dir + "input-probe.txt").c_str());\n  }\n  return names;', '  }\n  return names;'),
    ('o controle ocupado vale só por tempo', '(nowMs - lastMs < BUSY_MS || frame - lastFrame <= BUSY_FRAMES)', '(nowMs - lastMs < BUSY_MS)'),
    ('a procura 1 em 3 ignora o controle ocupado', 'frames <= FAST_FRAMES || frames % 3 == 0 || padBusy;', 'frames <= FAST_FRAMES || frames % 3 == 0;'),
    ('o KEYUP herdado vira remote', 'const bool orphanUp = pad && up && !seenDown;', 'const bool orphanUp = false;'),
    ('o eco do controle vira remote', 'if (remoteFlag || remoteOnly || (pad && !padBusy && !orphanUp)) e.cls = Class::Remote;', 'if (remoteFlag || remoteOnly || (pad && !orphanUp)) e.cls = Class::Remote;'),
    ('o bit REMOTE desconhecido (0) vale', 'const bool remoteFlag = remoteBit && (k.flags & remoteBit);', 'const bool remoteFlag = (k.flags & remoteBit) || !remoteBit;'),
    ('soltar a tecla do remote age', 'if (e.cls == Class::Remote && !up) {', 'if (e.cls == Class::Remote) {'),
    ('direcional para cima vira para baixo', 'case 0x5810: return UP;', 'case 0x5810: return DOWN;'),
    ('gatilho vira botao do remote', 'case 0x5815: return B;', 'case 0x5815: return B;\n    case 0x5806: return LT;'),
    ('o OK volta a ser o Menu', 'case 0x5814: return A;', 'case 0x5814: return START;'),
    ('o Back do remote volta a abrir as opcoes', 'case 0x5815: return B;', 'case 0x5815: return BACK;'),
    ('o Title nao volta', 'case 0x5887: return B;', 'case 0x5887: return NONE;'),
    ('o Info nao abre as opcoes', 'case 0x587C: return BACK;', 'case 0x587C: return NONE;'),
    ('segurar o OK seleciona de novo', 'e.remoteAct = e.button != NONE && (!repeat || e.button <= RIGHT);', 'e.remoteAct = e.button != NONE;'),
    ('segurar o direcional nao repete mais', 'e.remoteAct = e.button != NONE && (!repeat || e.button <= RIGHT);', 'e.remoteAct = e.button != NONE && !repeat;'),
    ('o Stop vira eco do controle com o controle ocupado', 'if (remoteFlag || remoteOnly || (pad', 'if (remoteFlag || (pad'),
    ('a tecla de media so age com o controle quieto', 'if (e.cls != Class::Pad) {\n      e.media', 'if (e.cls != Class::Pad && !padBusy) {\n      e.media'),
    ('o proximo e o anterior trocados', 'case 0x587A: return Media::Next; ', 'case 0x587A: return Media::Prev; '),
    ('o Play vira avancar', 'case 0x00FA: return Media::Play; ', 'case 0x00FA: return Media::Forward; '),
    ('o volume nao repete', 'return m == Media::Forward || m == Media::Rewind || m == Media::VolUp || m == Media::VolDown;', 'return m == Media::Forward || m == Media::Rewind;'),
    ('o Play repete e pausa de novo', 'return m == Media::Forward || m == Media::Rewind || m == Media::VolUp || m == Media::VolDown;', 'return true;'),
    ('soltar a tecla de media age', 'e.media != Media::None && (e.phase == Phase::Down ||', 'e.media != Media::None && (e.phase != Phase::Repeat ||'),
    ('o Mute vira volume-', 'case 0x00AE: return Media::VolDown;', 'case 0x00AE: return Media::VolDown;\n    case 0x00AD: return Media::VolDown;'),
    ('o digito 1 vira Play', 'case 0x00FA: return Media::Play; ', 'case 0x31: return Media::Play;\n    case 0x00FA: return Media::Play; '),
    ('o Hold nao segura no quadro do aperto e da soltura', 'if ((ending && seen) ||', 'if (ending ||'),
    ('o Hold nunca solta sozinho', ' || nowMs - lastMs > FAILSAFE_MS) {', ') {'),
    ('o Hold nunca renova o relogio da trava', 'dir = d; ending = false; lastMs = nowMs; }', 'dir = d; ending = false; if (d != dir) lastMs = nowMs; }'),
    ('o Hold nao solta com a soltura', 'void release() { ending = dir != 0; }', 'void release() { }'),
    ('vk desconhecido repete a cada tecla', 'std::find(unknown_.begin(), unknown_.end(), k.virtualKey) == unknown_.end() &&', 'true &&'),
    ('texto digitado entra como vk desconhecido', 'if (!text && !pad &&', 'if ((text || !text) && !pad &&'),
    ('a 1a tecla é só por classe', 'const std::array<uint32_t, 4> tup = {(uint32_t)e.cls, k.user, k.hid, (uint32_t)(k.flags & ~(uint16_t)0x0007)};', 'const std::array<uint32_t, 4> tup = {(uint32_t)e.cls, 0, 0, 0};'),
    ('a 1a tecla sem teto de linhas', 'if (first_.size() < MAX_FIRST && ', 'if ('),
    ('o log das teclas do controle some', 'if (pad && padLogged_ < MAX_PADLOG) {', 'if (false) {'),
    ('o log do controle sem teto', 'padLogged_ < MAX_PADLOG', 'true'),
    ('o resumo corta em 120 caracteres', 'char buf[512]; std::snprintf(buf, sizeof buf, fmt, a...);', 'char buf[120]; std::snprintf(buf, sizeof buf, fmt, a...);'),
    ('o resumo por variante some', '    note("resumo por variante, teclas(ultimo retorno): %s", s.c_str());\n', ''),
    ('o retorno da variante é logado a cada quadro', 'if (!seen_[i] || (r != lastRet_[i] && changes_[i] < 6)) {', 'if (true) {'),
    ('o resumo some', 'if (frames == SUMMARY_EVERY / 6 || frames % SUMMARY_EVERY == 0) summary();', ''),
    ('depois dos 5 s a procura segue em todo quadro', 'const bool scan = frames <= FAST_FRAMES || frames % 3 == 0 || padBusy;', 'const bool scan = true;'),
]
killed = 0
for name, old, new in MUTANTS:
    folder = WORK / 'mutant'
    shutil.rmtree(folder, ignore_errors=True)
    folder.mkdir(parents=True)
    for h in ('text_input.hpp', H):
        shutil.copyfile(SRC / h, folder / h)
    text = (folder / H).read_text()
    assert text.count(old) == 1, (name, 'o trecho do mutante não existe (ou não é único): atualize MUTANTS', old)
    (folder / H).write_text(text.replace(old, new))
    try:
        code, out = build_run(folder, folder / 'input_test')
    except subprocess.CalledProcessError:
        raise AssertionError(f'o mutante nem compila (inútil): {name}')
    assert code != 0 and ('FALHOU' in out or 'terminate called' in out), f'MUTANTE SOBREVIVEU: {name}'  # travou o teste (a chamada que "nao volta" escapou) tambem mata
    killed += 1
    print('mutante morto:', name, '->', out.count('FALHOU'), 'verificação(ões) falharam' if 'FALHOU' in out else 'o teste travou na chamada que não volta')
print(f'mutantes: {killed}/{len(MUTANTS)} mortos')
shutil.rmtree(WORK, ignore_errors=True)
print('PASS input')
