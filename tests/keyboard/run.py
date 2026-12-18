#!/usr/bin/env python3
"""Teclado da busca (rodada 0.4.3, frente T, issue #85): QWERTY como opção, digitação por chatpad/teclado USB (fila do XAM) e pelo teclado do PC.
(1) keyboard_test.cpp: layouts ABC/QWERTY, árabe intacto, tecla do XAM (letra, acento pelo unicode, Backspace, Enter, Esc, tecla fora da busca),
    a fila do XAM simulada quadro a quadro e o recuo de flags. (2) mutantes: cada um quebra um comportamento e o teste TEM de falhar.
(3) o app de PC de verdade (offscreen, rede fechada, sem conta): a opção desenha o layout, o árabe segue igual, o teclado do SDL digita (eventos
    reais na fila do SDL, XT_TYPE), Enter busca com o texto exato, tecla fora da busca não faz nada, a linha das Configurações grava a chave.
uso: run.py [raiz da árvore com client/build pronto] [pasta das PNG ou -] [grupos do app de PC]   (sem client/build só roda (1) e (2): TUBE360_KEYBOARD_UNIT_ONLY=1)"""
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else Path(__file__).resolve().parents[2]
PNG = Path(sys.argv[2]).resolve() if len(sys.argv) > 2 and sys.argv[2] != '-' else None
GROUPS = set(sys.argv[3:])   # vazio = tudo; senão só estes grupos do app de PC: layout, arabe, controle, pc, live, fora, config, xam (e pula a unidade e os mutantes)


def want(group): return not GROUPS or group in GROUPS
SRC = ROOT / 'client/src'
WORK = Path(os.environ.get('TUBE360_TEST_WORK') or tempfile.mkdtemp(prefix='tube360-keyboard-'))
WORK.mkdir(parents=True, exist_ok=True)
sys.path.insert(0, str(ROOT / 'tests'))
HEADERS = ['text_input.hpp', 'input_xam.hpp', 'keyboard_layout.hpp', 'i18n.hpp', 'i18n_ar.hpp']


def compile_and_run(src_dir, out):
    """Compila keyboard_test.cpp contra os cabeçalhos de `src_dir`; devolve (código de saída, saída)."""
    subprocess.run(['g++', '-std=c++20', '-Wall', '-I' + str(src_dir), str(ROOT / 'tests/keyboard/keyboard_test.cpp'), '-o', str(out)], check=True)
    r = subprocess.run([str(out)], capture_output=True, text=True)
    return r.returncode, r.stdout + r.stderr


if not GROUPS:
    # ---- (1) o teste de unidade
    code, out = compile_and_run(SRC, WORK / 'keyboard_test')
    print(out.strip())
    assert code == 0, 'keyboard_test falhou'

    # ---- (2) mutantes: (nome, arquivo, trecho, troca). O trecho tem de existir uma vez; o teste tem de falhar.
    MUTANTS = [
        ('busca inativa passa a editar a consulta', 'text_input.hpp', '  if (!active) return r;\n', ''),
        ('soltar a tecla digita de novo', 'text_input.hpp', '  if (k.flags & KEYUP) return std::nullopt;\n', ''),
        ('Backspace apaga um byte, não o caractere', 'text_input.hpp', '  while (i && ((unsigned char)query[i] & 0xC0) == 0x80) --i;\n', ''),
        ('teto da consulta frouxo', 'text_input.hpp', 'query.size() + clean.size() > MAX_QUERY', 'query.size() + clean.size() > MAX_QUERY + 1'),
        ('0x7F (DEL) vira texto', 'text_input.hpp', 'cp != 0x7F && ', ''),
        ('uso privado vira texto', 'text_input.hpp', '!(cp >= 0xD800 && cp <= 0xF8FF)', '!(cp >= 0xD800 && cp <= 0xDFFF)'),
        ('Enter não busca', 'text_input.hpp', 'if (k.virtualKey == VK_RETURN) return Key{Kind::Submit, {}};', ''),
        ('variante recusada pelo XAM impede de tentar a próxima', 'input_xam.hpp', 'for (size_t i = 0; i < NV && chosen < 0; ++i)', 'for (size_t i = 0; i < 1 && chosen < 0; ++i)'),
        ('o árabe passa a seguir o QWERTY', 'keyboard_layout.hpp', 'if (layout == Layout::QWERTY && lang != i18n::Lang::AR)', 'if (layout == Layout::QWERTY)'),
        ('QWERTY de 9 teclas na 3ª fileira', 'keyboard_layout.hpp', '"asdfghjkl&"', '"asdfghjkl"'),
        ('opção inválida não cai no ABC', 'keyboard_layout.hpp', 'return value == "qwerty" ? Layout::QWERTY : Layout::ABC;', 'return value == "abc" ? Layout::ABC : Layout::QWERTY;'),
        ('o controle na fila esconde do log a 1ª tecla do chatpad', 'input_xam.hpp', 'else e.cls = pad ? Class::Pad : Class::Keyboard;', 'else e.cls = Class::Pad;'),
        ('a linha da fila vazia apaga a da tecla no mesmo quadro', 'input_xam.hpp', 'lines.emplace_back(buf);', 'lines.assign(1, buf);'),
    ]
    killed = 0
    for name, header, old, new in MUTANTS:
        folder = WORK / 'mutant'
        shutil.rmtree(folder, ignore_errors=True)
        folder.mkdir(parents=True)
        for h in HEADERS:
            shutil.copyfile(SRC / h, folder / h)
        text = (folder / header).read_text()
        assert text.count(old) == 1, (name, 'o trecho do mutante não existe (ou não é único): atualize MUTANTS', old)
        (folder / header).write_text(text.replace(old, new))
        code, out = compile_and_run(folder, folder / 'keyboard_test')
        assert code != 0 and 'FALHOU' in out, f'MUTANTE SOBREVIVEU: {name}'
        killed += 1
        print('mutante morto:', name, '->', out.count('FALHOU'), 'verificação(ões) falharam')
    print(f'mutantes: {killed}/{len(MUTANTS)} mortos')

if os.environ.get('TUBE360_KEYBOARD_UNIT_ONLY') or not (ROOT / 'client/build').exists():
    print('PASS keyboard (unidade + mutantes)')
    if not os.environ.get('TUBE360_TEST_WORK'):
        shutil.rmtree(WORK, ignore_errors=True)
    sys.exit(0)

# ---- (3) o app de PC
import numpy as np
from PIL import Image
import offscreen
from settings_nav import seq

B = offscreen.prepare(ROOT, WORK)
ARABIC_ROW1 = 'ابتثجحخدذر'
n_shots = 0


def shot(name, keys='', lang='en', settings='', screen='search', **kw):
    global n_shots
    n_shots += 1
    r = offscreen.shoot(ROOT, B, WORK, name, lang=lang, keys=keys, signed=False, settings=settings, XT_SCREEN=screen, XT_SEARCH_TEXT='', **kw)
    if PNG:
        PNG.mkdir(parents=True, exist_ok=True)
        r['image'].save(PNG / f'teclado-{name}.png')
    return r


def layout_lines(log):
    return [l.split('teclas: ', 1)[1] for l in log.splitlines() if l.startswith('teclas: ')]


def key_grid(image):
    scale = image.width / 1280
    return np.asarray(image.crop((round(136 * scale), round(200 * scale), round(790 * scale), round(448 * scale)))).astype(int)


def text_ink(image):
    """O texto digitado na caixa de busca (recorte justo dos pixels claros e sem cor; o cursor é vermelho)."""
    scale = image.width / 1280
    box = np.asarray(image.crop((round(196 * scale), round(112 * scale), round(1180 * scale), round(172 * scale)))).astype(int)
    mask = box.min(-1) > 150
    ys, xs = np.where(mask)
    assert len(xs), 'a caixa de busca está vazia'
    return mask[ys.min():ys.max() + 1, xs.min():xs.max() + 1]


def searched_once(r):
    """As consultas sem repetição seguida: a busca instantânea (F) pede os primeiros resultados depois da pausa e o Enter/Menu pede a busca de verdade, as duas com o texto digitado."""
    out = []
    for q in searched(r):
        if not out or out[-1] != q:
            out.append(q)
    return out


def searched(r):
    return re.findall(r'search=1 .* query=(.*)', r['audit'])


if want('layout'):
    # padrão: ABC, e o log diz qual layout está na tela
    abc = shot('abc', lang='pt')
    assert layout_lines(abc['log']) == ['layout=abc linha1=abcdefghij linha2=klmnopqrst'], layout_lines(abc['log'])
    qwerty = shot('qwerty-pt', lang='pt', settings='keyboard_layout=qwerty\n')
    assert layout_lines(qwerty['log']) == ['layout=qwerty linha1=1234567890 linha2=qwertyuiop'], layout_lines(qwerty['log'])
    assert (key_grid(abc['image']) != key_grid(qwerty['image'])).any(), 'a grade não mudou com a opção'
    # a opção ausente ou inválida cai no padrão (a mesma grade do ABC, pixel a pixel)
    for junk in ('keyboard_layout=azerty\n', 'keyboard_layout=\n', 'keyboard_layout=QWERTY\n'):
        r = shot('qwerty-invalida', lang='pt', settings=junk)
        assert layout_lines(r['log']) == ['layout=abc linha1=abcdefghij linha2=klmnopqrst'], (junk, layout_lines(r['log']))
        assert (key_grid(r['image']) == key_grid(abc['image'])).all(), junk
    print('ok layout: ABC padrão, QWERTY pela opção, valor inválido volta ao ABC')

if want('arabe'):
    # árabe intacto: com QWERTY ligado o RB leva ao teclado árabe e a grade é a mesma do ABC
    ar_q = shot('ar-qwerty', keys=']', settings='keyboard_layout=qwerty\n')
    ar_a = shot('ar-abc', keys=']')
    assert layout_lines(ar_q['log'])[-1].startswith(f'layout=qwerty linha1={ARABIC_ROW1}'), layout_lines(ar_q['log'])
    assert (key_grid(ar_q['image']) == key_grid(ar_a['image'])).all(), 'o árabe mudou com a opção QWERTY'
    # interface em árabe: o teclado é o árabe e o RB leva ao latino, que segue a opção
    ui_ar = shot('ui-ar-qwerty', keys=']', lang='ar', settings='keyboard_layout=qwerty\n')
    assert layout_lines(ui_ar['log'])[0].startswith(f'layout=qwerty linha1={ARABIC_ROW1}'), layout_lines(ui_ar['log'])
    assert layout_lines(ui_ar['log'])[-1] == 'layout=qwerty linha1=1234567890 linha2=qwertyuiop', layout_lines(ui_ar['log'])
    print('ok árabe: igual com a opção QWERTY; em árabe o latino do RB segue a opção')


def gamepad_keys(text, layout_rows):
    """Teclas do controle (XT_KEYS) que digitam `text` na grade, a partir da célula (0, 0)."""
    keys, row, col = '', 0, 0
    for ch in text:
        target = next((r, c) for r, line in enumerate(layout_rows) for c, k in enumerate(line) if k == ch)
        keys += ('D' if target[0] > row else 'U') * abs(target[0] - row) + ('R' if target[1] > col else 'L') * abs(target[1] - col) + 'A'
        row, col = target
    return keys


# o QWERTY digita com o controle: a mesma palavra sai igual nos dois layouts
QWERTY_ROWS = ['1234567890', 'qwertyuiop', 'asdfghjkl&', "zxcvbnm-'."]
ABC_ROWS = ['abcdefghij', 'klmnopqrst', 'uvwxyz&-\'.', '1234567890']
if want('controle'):
    by_pad_q = shot('digita-controle-qwerty', keys=gamepad_keys('tube', QWERTY_ROWS), settings='keyboard_layout=qwerty\n', ms=3200 + 300 * 20)
    by_pad_a = shot('digita-controle-abc', keys=gamepad_keys('tube', ABC_ROWS), ms=3200 + 300 * 20)
    assert text_ink(by_pad_q['image']).shape == text_ink(by_pad_a['image']).shape and (text_ink(by_pad_q['image']) == text_ink(by_pad_a['image'])).all()
    print('ok controle: "tube" digitado nos dois layouts dá o mesmo texto')

TYPE = dict(XT_TYPE_AFTER=1200, XT_TYPE_MS=90)
if want('pc'):
    # o teclado do PC (eventos do SDL de verdade na fila do SDL): letras, espaço, acento, Backspace, Enter
    ref_pad = shot('digita-controle-referencia', keys=gamepad_keys('tube', ABC_ROWS), ms=3200 + 300 * 20)
    pc = shot('pc-texto', lang='pt', ms=1200 + 90 * 6 + 2500, XT_TYPE='tube', **TYPE)
    assert (text_ink(pc['image']) == text_ink(ref_pad['image'])).all() and text_ink(pc['image']).shape == text_ink(ref_pad['image']).shape, 'o teclado do PC não digitou o mesmo que o controle'
    for text, typed in (('ola mundo', 'ola mundo\n'), ('café com açaí', 'café com açaí\n'), ('abc', 'abcxy\b\b\n'), ('go', 'ola\b\b\bgo\n'),
                        ('caf', 'café\b\n'), ('aç', 'ação\b\b\n')):   # Backspace leva o caractere de 2 bytes inteiro (meio é UTF-8 inválido na consulta)
        r = shot('pc-busca', lang='en', ms=1200 + 90 * (len(typed) + 2) + 3500, XT_TYPE=typed, **TYPE)
        assert searched(r) == [text], (typed, searched(r), r['audit'])  # a consulta que chegou ao transporte, byte a byte (Enter NÃO digitou a tecla em foco)
        assert 'captura navegação: search' in r['log'], r['log'][-600:]
    print('ok teclado do PC: texto, acento, Backspace e Enter (busca) com o texto exato; Enter não digita a tecla em foco')
    # Enter com a busca vazia não busca
    r = shot('pc-vazio', ms=4000, XT_TYPE='\n', **TYPE)
    assert searched(r) == [], r['audit']


def live(name, seconds=10, **env_extra):
    """O app sem XT_SHOT (com ele o main zera os botões do controle a cada quadro e esconderia o Enter virando A e o Backspace virando X): roda inteiro e é encerrado pelo
    tempo. Devolve (log, audit)."""
    assets = WORK / name
    shutil.rmtree(assets, ignore_errors=True)
    assets.mkdir(parents=True)
    for font in (ROOT / 'client/assets').glob('*.ttf'):
        shutil.copyfile(font, assets / font.name)
    (assets / 'settings.txt').write_text('lang=en\nsound=tv\ncols=4\nvideo_mode=auto\ntext_size=0\noutput_height=720\n')
    env = {k: v for k, v in os.environ.items() if not k.startswith(('XT_', 'F47_'))}
    env.update(HOME=str(assets / 'home'), XDG_CONFIG_HOME=str(assets / 'config'), XDG_CACHE_HOME=str(assets / 'cache'), SDL_VIDEO_DRIVER='offscreen', SDL_AUDIO_DRIVER='dummy',
               SDL_AUDIODRIVER='dummy', LP_NUM_THREADS='2', XT_CAST_DISABLE='1', XT_ASSETS=str(assets), F47_REPLAY=str(B / 'replay'), XT_ACCOUNT_FIXTURES=str(B / 'accounts'),
               F47_AUDIT=str(assets / 'audit.txt'), XT_SCREEN='search', XT_SEARCH_TEXT='', XT_TYPE_AFTER='1500', XT_TYPE_MS='100')
    env.update({k: str(v) for k, v in env_extra.items()})
    with (assets / 'log.txt').open('w') as log:
        try:
            subprocess.run([str(B / 'tube360-replay')], env=env, cwd=assets, stdout=log, stderr=subprocess.STDOUT, timeout=seconds)
        except subprocess.TimeoutExpired:
            pass   # o app não tem fim por conta própria
    return (assets / 'log.txt').read_text(), (assets / 'audit.txt').read_text()


if want('live'):
    # no laço de entrada de verdade (sem XT_SHOT): Enter busca uma vez e Backspace apaga UM caractere. O PC também aciona A (Enter) e X (Backspace); se o X valesse junto
    # com o texto, apagaria dois (o mutante de fiação, searchTyping e searchInput no mesmo quadro, cai aqui). O A não deixa rastro visível, por isso o Enter só prova a busca única.
    log, audit = live('pc-ao-vivo-enter', XT_TYPE='ola\n')
    assert re.findall(r'search=1 .* query=(.*)', audit) == ['ola'], audit
    assert 'navegação search' in log and '-> Player' not in log, log[-900:]
    log, audit = live('pc-ao-vivo-backspace', XT_TYPE='abx\b\n')
    assert re.findall(r'search=1 .* query=(.*)', audit) == ['ab'], audit
    print('ok teclado do PC ao vivo: Enter busca uma vez, sem abrir resultado; Backspace apaga um caractere só')

if want('fora'):
    # tecla fora da busca não faz nada: na Início o texto e o Enter não viram busca nem ação
    home = shot('pc-fora-da-busca', screen='', ms=1200 + 90 * 8 + 2500, XT_TYPE='ola mundo\n', **TYPE)
    assert searched(home) == [], home['audit']
    assert 'captura navegação: search' not in home['log']
    # o que se digitou na Início não espera a busca abrir: o mesmo caminho (esquerda, baixo, A abre a busca; Menu busca), com o texto digitado ANTES de abrir a busca não busca nada
    # e, digitado DEPOIS de abrir, busca (o controle da prova)
    OPEN_SEARCH = '...LDA...S'
    stale = shot('pc-texto-antes', screen='', keys=OPEN_SEARCH, ms=6500, XT_TYPE='ola mundo', XT_TYPE_AFTER=200, XT_TYPE_MS=40)
    assert searched(stale) == [] and 'Home -> Busca' in stale['log'], (searched(stale), stale['log'][-500:])
    control = shot('pc-texto-depois', screen='', keys=OPEN_SEARCH, ms=6500, XT_TYPE='ola mundo', XT_TYPE_AFTER=2200, XT_TYPE_MS=40)
    assert searched_once(control) == ['ola mundo'], (searched(control), control['audit'])
    print('ok fora da busca: o texto do teclado na Início não busca nada e não fica esperando a busca abrir')

if want('config'):
    # a opção nas Configurações: a linha 22 liga o QWERTY e grava a chave; outra vez volta ao ABC
    on = shot('config-liga', screen='settings', keys=seq(22, 'R'), settings='', ms=3000 + 300 * 12)
    assert re.search(r'^keyboard_layout=qwerty$', on['settings'], re.M), on['settings']
    off = shot('config-desliga', screen='settings', keys=seq(22, 'R'), settings='keyboard_layout=qwerty\n', ms=3000 + 300 * 12)
    assert re.search(r'^keyboard_layout=qwerty$', off['settings'], re.M) is None and re.search(r'^keyboard_layout=abc$', off['settings'], re.M), off['settings']
    print('ok Configurações: a linha 22 alterna e grava keyboard_layout')



def chatpad(text, after_up=True):
    """Teclas do XAM (XT_XAM) para `text`, como o chatpad as manda: KEYDOWN com o caractere no `unicode` e o KEYUP no mesmo quadro."""
    out = []
    for ch in text:
        if ch == '\n':
            out.append('d:d:1,d:d:2')
            continue
        vk = ord(ch.upper()) if ch.isascii() and ch.isalnum() else 0x20 if ch == ' ' else 0
        out.append(f'{vk:x}:{ord(ch):x}:1' + (f',{vk:x}:{ord(ch):x}:2' if after_up else ''))
    return ' '.join(out)


if want('xam'):
    # A fila do XAM do Xbox (chatpad, teclado USB) simulada no app de PC pelo MESMO Selector (input_xam.hpp) e pela mesma cadeia de entrada (XT_XAM). No PC o texto do
    # SDL só entra com a busca aberta; a fila do XAM chega em qualquer tela, com o controle junto (VK_PAD_*). Os grupos acima não passam por esse caminho.
    XAM = dict(XT_XAM_MS=40)
    # (1) digitado na Início (Enter incluso): descartado no fim do quadro, não espera a busca abrir; o controle da prova digita depois de abrir
    OPEN_SEARCH = '...LDA...S'
    stale = shot('xam-antes-da-busca', screen='', keys=OPEN_SEARCH, ms=6500, XT_XAM=chatpad('ola\n'), XT_XAM_AFTER=200, **XAM)
    assert searched(stale) == [] and 'Home -> Busca' in stale['log'], (searched(stale), stale['log'][-600:])
    fresh = shot('xam-depois-da-busca', screen='', keys=OPEN_SEARCH, ms=6500, XT_XAM=chatpad('ola mundo'), XT_XAM_AFTER=2200, **XAM)
    assert searched_once(fresh) == ['ola mundo'], (searched(fresh), fresh['audit'])
    # (2) os botões do controle também chegam na fila (VK_PAD_*): nenhum vira texto nem ação. O A do controle digita "a" uma vez (pelo estado do controle);
    # na fila vêm A, B, X, Y, Start, Back, direcional, LB e RB do controle, e depois "tube" + Enter do chatpad: a busca é "atube", uma vez
    pad = ','.join(f'{vk:x}:0:{fl}' for vk in (0x5800, 0x5801, 0x5802, 0x5803, 0x5814, 0x5815, 0x5810, 0x5811, 0x5812, 0x5813, 0x5804, 0x5805) for fl in (1, 2))
    mixed = shot('xam-controle-na-fila', keys='A', ms=5500, XT_XAM=pad + ' ' + chatpad('tube\n'), XT_XAM_AFTER=900, XT_XAM_PAD='0-6000', **XAM)  # o SDL "viu" o controle o tempo todo
    assert searched_once(mixed) == ['atube'], (searched(mixed), mixed['audit'])
    assert 'input: primeira tecla de controle (variante A): vk=0x5800' in mixed['log'], mixed['log'][-900:]
    assert 'primeira tecla de teclado/chatpad (variante A): vk=0x0054 unicode=0x0074 flags=0x0001' in mixed['log'], mixed['log'][-900:]
    assert mixed['log'].count('primeira tecla') == 2, mixed['log'][-900:]
    # (3) painel de filtros aberto (LB) por cima da busca: o chatpad não mexe na consulta atrás dele nem busca com Enter; depois de fechar (B), Menu
    # com a consulta vazia não busca. O controle da prova digita depois de fechar o painel
    FILTERS = '[....B..S'
    behind = shot('xam-filtros-abertos', keys=FILTERS, ms=5000, XT_XAM=chatpad('abc\n'), XT_XAM_AFTER=700, **XAM)
    assert searched(behind) == [] and 'input: ligado: camada 1 na ordem' in behind['log'], (searched(behind), behind['audit'])
    after = shot('xam-filtros-fechados', keys=FILTERS, ms=5000, XT_XAM=chatpad('abc\n'), XT_XAM_AFTER=2000, **XAM)
    assert searched_once(after) == ['abc'], (searched(after), after['audit'])
    # (4) Media Remote: sem controle do SDL por perto (nenhuma faixa de XT_XAM_PAD) o direcional da fila entra como classe remote, vai ao log e dispara o botão (acao=)
    base = shot('xam-remote-base', keys='', ms=3500, XT_XAM='41:61:2', XT_XAM_AFTER=300, **XAM)
    moved = shot('xam-remote-direita', keys='', ms=3500, XT_XAM=','.join(f'{vk:x}:0:{fl}' for vk in (0x5813, 0x5813, 0x5811) for fl in (1, 2)), XT_XAM_AFTER=300, **XAM)
    assert 'input: primeira tecla de remote (variante A): vk=0x5813' in moved['log'], moved['log'][-900:]
    assert 'classe=remote controle_ocupado=0 sdl_ha_ms=-1 acao=direita' in moved['log'] and 'acao=baixo' in moved['log'], moved['log'][-900:]
    assert moved['log'].count('acao=direita') == 2 and moved['log'].count('acao=baixo') == 1, moved['log'][-900:]  # KEYDOWN age, KEYUP não
    assert 'primeira tecla de remote' not in base['log'] and 'primeira tecla de controle' not in base['log'], base['log'][-600:]
    # o efeito do botão (in.fired) não aparece em captura: a bancada com captura limpa `in` depois da entrada (main.cpp, `if (shotPath) { in.clear()`); por isso o log diz `acao=`
    # (5) dupla ação depois de quadro lento: o SDL vê o A (faixa 1400-1450) e o quadro seguinte demora 600 ms (XT_XAM_STALL); o mesmo A chega pela fila nesse quadro. O eco do
    # controle não pode virar remote: o controle conta como ocupado por 3 quadros, não só por 400 ms
    slow = shot('xam-eco-depois-de-quadro-lento', keys='', ms=4500, XT_XAM='5800:0:1,5800:0:2', XT_XAM_AFTER=1500, XT_XAM_PAD='1400-1450', XT_XAM_STALL='1400:600', **XAM)
    assert 'pad vk=0x5800 flags=0x0001 classe=controle controle_ocupado=1' in slow['log'] and 'classe=remote' not in slow['log'] and 'acao=A' not in slow['log'], slow['log'][-900:]
    # o mesmo A sem o SDL ter visto nada é do remote e age uma vez
    alone = shot('xam-a-do-remote', keys='', ms=4500, XT_XAM='5800:0:1,5800:0:2', XT_XAM_AFTER=1500, **XAM)
    assert alone['log'].count('acao=A') == 1 and 'classe=remote' in alone['log'], alone['log'][-900:]
    # (6) o KEYUP do A que abriu o app (fila herdada no 1º quadro, sem KEYDOWN nesta sessão) é do controle: não vira "remote chegou"; o remote de verdade depois aparece
    stale_up = shot('xam-keyup-herdado', keys='', ms=3500, XT_XAM='5800:0:2 5810:0:11', XT_XAM_AFTER=100, **XAM)
    assert 'primeira tecla de controle (variante A): vk=0x5800 unicode=0x0000 flags=0x0002' in stale_up['log'], stale_up['log'][-900:]
    assert 'primeira tecla de remote (variante A): vk=0x5810 unicode=0x0000 flags=0x0011 extras=0x0010' in stale_up['log'], stale_up['log'][-900:]
    assert stale_up['log'].count('primeira tecla de remote') == 1, stale_up['log'][-900:]
    # (7) marcador no HD: cada variante é anunciada no log ANTES da chamada e o marcador some depois; um marcador deixado pela abertura anterior (o console travou na D)
    # faz a abertura seguinte pular a D, e a lista vai para o HD
    first = shot('xam-marcador', keys='', ms=3500, XT_XAM='41:61:2', XT_XAM_AFTER=300, **XAM)
    log = first['log']
    order = [l.split('tentando variante ')[1].split(' ')[0] for l in log.splitlines() if 'input: tentando variante' in l]
    assert order == ['A', 'E0', 'E1', 'E2', 'E3', 'D', 'C'], order
    assert not (first['assets'] / 'input-probe.txt').exists() and not (first['assets'] / 'input-skip.txt').exists()
    (first['assets'] / 'input-probe.txt').write_text('D\n')
    second = shot('xam-marcador', keys='', ms=3500, XT_XAM='41:61:2', XT_XAM_AFTER=300, keep=True, **XAM)
    assert 'input: variante D pulada (travou na abertura anterior)' in second['log'], second['log'][-900:]
    assert 'tentando variante D' not in second['log'] and 'tentando variante C' in second['log'], second['log'][-900:]
    assert not (second['assets'] / 'input-probe.txt').exists() and (second['assets'] / 'input-skip.txt').read_text().split() == ['D']
    print('ok fila do XAM no app: na Início descartada; controle na fila não digita nem age; filtros por cima não deixam digitar; remote age uma vez, eco depois de quadro lento e KEYUP herdado não; marcador e variante pulada')

print('PASS keyboard', n_shots, 'capturas')
if not os.environ.get('TUBE360_TEST_WORK'):
    shutil.rmtree(WORK, ignore_errors=True)
