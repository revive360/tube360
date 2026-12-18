#!/usr/bin/env python3
"""Mutantes da capa do Aurora: cada um quebra UMA regra de client/src/aurora_art.hpp numa cópia e o aurora-art-test tem que cair.

Uso: mutants.py [--work PASTA] [--jobs N] [nome ...]
O teste sem mutação tem que passar (senão o resultado não vale). Mutante que sobrevive = a regra não está protegida: sai com código 1.
Compila cada cópia com g++ direto (cópia do header na frente do include path); não toca no header do repositório."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import argparse
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
HEADER = ROOT / 'client/src/aurora_art.hpp'

# nome, regra quebrada, trecho original (aparece UMA vez), trecho trocado
MUTANTS = [
    # o tamanho é conferido duas vezes (no stat, para não ler arte grande, e no que foi lido, que pode ter mudado depois do stat):
    # tirar só a do stat é mutante equivalente; a do que foi lido cai no teste do arquivo que cresceu
    ('substitui-arte-real', 'só o placeholder de 2048 bytes se troca', 'if (b.size() != (size_t)placeholderBytes || b.compare', 'if (b.size() < 0x61C || b.compare'),
    ('substitui-qualquer-2048', 'só o placeholder do Aurora se troca, não qualquer arquivo de 2048 bytes', 'return isPlaceholder(bytes) ? Verdict::Replace : Verdict::Keep;', 'return Verdict::Replace;'),
    ('nao-olha-a-assinatura', 'o placeholder começa com RXEA', 'b.compare(0, 4, "RXEA") || ', ''),
    ('nao-olha-o-total', 'o placeholder não tem total de textura', ' || be32(8)) return false;', ') return false;'),
    ('nao-olha-as-entradas', 'nenhuma entrada do placeholder tem tamanho', '  for (size_t entry = 0; entry < 25; ++entry) if (be32(0x14 + entry * 0x40 + 4)) return false;\n', ''),
    ('olha-poucas-entradas', 'as 25 entradas são conferidas', 'entry < 25', 'entry < 3'),
    ('ilegivel-vira-placeholder', 'arquivo de 2048 bytes que não se deixa ler fica', 'bytes)) return Verdict::Unknown;', 'bytes)) return Verdict::Replace;'),
    ('placeholder-2047', 'o placeholder tem exatamente 2048 bytes', 'placeholderBytes = 2048;', 'placeholderBytes = 2047;'),
    ('ausente-nao-entra', 'arquivo ausente também recebe a arte', 'if (e.kind == Entry::Absent) return Verdict::Replace;', 'if (e.kind == Entry::Absent) return Verdict::Keep;'),
    ('pasta-de-outro-titulo', 'só entra em 58545542_*', 'if (name.size() != 17 || name.compare(0, 9, "58545542_")) return false;', 'if (name.size() != 17) return false;'),
    ('nome-sem-tamanho', 'só entra em 58545542_ mais oito hexadecimais', 'if (name.size() != 17 || name.compare(0, 9, "58545542_")) return false;', 'if (name.compare(0, 9, "58545542_")) return false;'),
    ('nome-sem-hexadecimal', 'só entra em 58545542_ mais oito hexadecimais', 'return std::isxdigit(c) != 0; });', 'return true; });'),
    ('entra-em-arquivo-com-nome-de-pasta', 'só entra em pasta de verdade', 'if (fs.info(folder).kind != Entry::Dir) continue;', ''),
    ('nao-confere-antes-de-trocar', 'o destino é conferido de novo antes da troca', 'if (judge(fs, file) != Verdict::Replace) { fs.remove(temp); return Outcome::Kept; }', ''),
    ('reconfere-so-o-tamanho', 'a conferência antes da troca olha o conteúdo', 'if (judge(fs, file) != Verdict::Replace) {', 'if (fs.info(file).kind == Entry::File && fs.info(file).size != placeholderBytes) {'),
    ('nao-confere-depois-de-gravar', 'a arte gravada é lida de volta', 'if (!fs.same(file, art->data(), art->size())) {', 'if (false) {'),
    ('aceita-arte-de-2048', 'a arte nunca tem o tamanho do placeholder (senão regrava toda execução)', 'art->size() <= (size_t)placeholderBytes) { say', 'false) { say'),
    ('nao-limpa-tmp-que-falhou', 'falha não deixa .tmp', '  if (error) {\n    fs.remove(temp);\n    if (error == ECANCELED)', '  if (error) {\n    if (error == ECANCELED)'),
    ('nao-limpa-tmp-velho', 'sobra de uma queda não trava a gravação', 'if (fs.info(temp).kind != Entry::Absent) fs.remove(temp);', ''),
    ('grava-direto-no-destino', 'grava ao lado e troca (nunca um arquivo pela metade)', 'temp = file + ".tmp";', 'temp = file;'),
    ('capa-no-lugar-do-fundo', 'cada tipo recebe a sua arte', 'source(kind);\n  if (!art', 'source((kind + 1) % kindCount);\n  if (!art'),
    ('sem-log-por-pasta', 'uma linha de log por pasta', '      say(line);', ''),
    ('conta-raiz-inexistente', 'raiz sem Data/GameData não conta nem cria nada', '    if (!ok) continue;\n    ++r.roots;', '    ++r.roots;'),
    ('ignora-parada-na-gravacao', 'o pedido de parada interrompe a gravação', '      if (stop()) { error = ECANCELED; break; }', ''),
    ('sobrescreve-no-disco', 'a gravação nunca passa por cima de arquivo existente', 'int flags = O_WRONLY | O_CREAT | O_EXCL;', 'int flags = O_WRONLY | O_CREAT | O_TRUNC;'),
    ('sem-hash', 'a arte embutida é conferida antes de ir para o disco', ' || fnv1a(out.data(), size) != hash) return nullptr;', ') return nullptr;'),
    ('sem-parada-no-destrutor', 'sair do app pede parada à thread', '    state->stop = true;\n    for (unsigned waited', '    for (unsigned waited'),
    ('espera-a-thread-presa', 'gravação travada não prende a saída do app', 'SDL_DetachThread(thread);', 'SDL_WaitThread(thread, nullptr);'),
    ('excecao-derruba', 'exceção na thread não derruba o app', '    } catch (...) {', '    } catch (int) {'),
    ('log-depois-de-sair', 'depois da saída a thread não escreve mais no log', 'if (!s.stop && s.config.log) s.config.log(line); };', 'if (s.config.log) s.config.log(line); };'),
    ('raizes-repetidas', 'a mesma raiz não entra duas vezes', 'if (!strcasecmp(have.c_str(), root.c_str())) return;', ''),
    ('launch-ini-com-ponto-ponto', 'launch.ini não leva para fora do Aurora', 'if (part == ".." || ++parts > 8', 'if (++parts > 8'),
    ('launch-ini-outra-secao', 'só vale o Default da seção [Paths]', 'if (!paths || eq == std::string::npos) continue;', 'if (eq == std::string::npos) continue;'),
    ('desligador-ignorado', 'no-aurora-art.txt desliga', 'if (disk.info(assets + "no-aurora-art.txt").kind == Entry::File) {', 'if (false) {'),
    ('espera-inicial-ignorada', 'a gravação só começa depois da espera', 'waited < s.config.delayMs && !s.stop', 'false && !s.stop'),
    ('troca-sem-flush', 'o .tmp vai para o disco antes da troca', '    if (!error && ::fsync(fd)) error = errno ? errno : EIO;\n', ''),
    ('segura-a-arte-na-memoria', 'a arte descomprimida sai da memória quando a thread termina', '    s.config.source = nullptr;', ''),
]


def build(work: Path, name: str, header: str, embedded: Path, jobs_hint: int) -> Path:
    directory = work / name
    directory.mkdir()
    (directory / 'aurora_art.hpp').write_text(header)
    sdl = subprocess.run(['pkg-config', '--cflags', '--libs', 'sdl3'], capture_output=True, text=True, check=True).stdout.split()
    binary = directory / 'test'
    command = ['g++', '-std=c++20', '-O0', '-w', f'-DAURORA_ART_DIR="{ROOT / "art/aurora"}"', f'-I{directory}', f'-I{ROOT / "client/src"}',
               f'-I{ROOT / "client/third_party"}', str(ROOT / 'tests/aurora-art/test.cpp'), str(embedded), *sdl, '-o', str(binary)]
    done = subprocess.run(command, capture_output=True, text=True)
    if done.returncode:
        raise SystemExit(f'{name}: nao compilou\n{done.stderr[-2000:]}')
    return binary


def run(binary: Path, scratch: Path):
    try:
        done = subprocess.run([str(binary), str(scratch)], capture_output=True, text=True, timeout=40)
    except subprocess.TimeoutExpired:
        return 'travou (timeout de 40 s)'
    if done.returncode == 0:
        return None
    lines = [l for l in done.stdout.splitlines() if l.startswith('FALHOU:')]
    return lines[0][:150] if lines else f'saiu com codigo {done.returncode} ({done.stderr.strip()[:100]})'


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument('--work', default=None)
    parser.add_argument('--jobs', type=int, default=3)
    parser.add_argument('names', nargs='*')
    args = parser.parse_args()
    work = Path(tempfile.mkdtemp(prefix='aurora-mutants-', dir=args.work))
    try:
        embedded = work / 'embedded.o'
        source = work / 'embedded.c'
        subprocess.run([sys.executable, str(ROOT / 'tools/embed-aurora-art.py'), str(source), *sorted(str(p) for p in (ROOT / 'art/aurora').glob('*.asset'))], check=True)
        subprocess.run(['gcc', '-c', '-O1', str(source), '-o', str(embedded)], check=True)
        original = HEADER.read_text()
        chosen = [m for m in MUTANTS if not args.names or m[0] in args.names]
        for name, rule, old, new in chosen:
            if original.count(old) != 1:
                raise SystemExit(f'{name}: o trecho original aparece {original.count(old)} vezes (esperado 1); o mutante ficou velho')

        def one(item):
            name, rule, old, new = item
            binary = build(work, name, original.replace(old, new), embedded, args.jobs)
            scratch = work / f'{name}-run'
            scratch.mkdir()
            return name, rule, run(binary, scratch)

        base = build(work, 'sem-mutacao', original, embedded, 1)
        scratch = work / 'sem-mutacao-run'
        scratch.mkdir()
        baseline = run(base, scratch)
        if baseline:
            print(f'O teste sem mutacao FALHOU: {baseline}')
            return 2
        print('sem mutacao: passa')
        survivors = []
        with ThreadPoolExecutor(max_workers=args.jobs) as pool:
            for name, rule, result in pool.map(one, chosen):
                if result is None:
                    survivors.append(name)
                    print(f'SOBREVIVEU  {name}: {rule}')
                else:
                    print(f'morto       {name}: {result}')
        print(f'{len(chosen) - len(survivors)} de {len(chosen)} mutantes mortos')
        return 1 if survivors else 0
    finally:
        shutil.rmtree(work, ignore_errors=True)


if __name__ == '__main__':
    sys.exit(main())
