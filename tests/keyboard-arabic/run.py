#!/usr/bin/env python3
"""Teclado da busca: o RB alterna entre o teclado do idioma e o árabe em qualquer idioma (em árabe: entre árabe e latino), no app de PC de verdade
(offscreen, rede fechada, sem conta real). A dica do RB diz para onde ele leva. O árabe digitado tem de sair certo (RTL, letras ligadas) com a
interface em inglês, português ou espanhol, e a busca tem de sair com o texto exato.
Provas: (1) a tecla de cada célula e a dica, pelo log da bancada ("busca: teclas=... dica=..."), e nos pixels a dica desenhada muda com o RB e volta; (2) pixels: a grade e a caixa de busca com a
interface em inglês são iguais às da interface em árabe com o mesmo texto; (3) o pedido de busca chega com o texto digitado, byte a byte (audit da bancada).
uso: run.py <raiz da árvore com client/build pronto> [pasta das PNG] [nomes dos casos...]"""
import os
import re
import shutil
import sys
import tempfile
from pathlib import Path
import numpy as np
from PIL import Image

ROOT = Path(sys.argv[1]).resolve()
sys.path.insert(0, str(ROOT / 'tests'))
import offscreen

PNG = Path(sys.argv[2]).resolve() if len(sys.argv) > 2 else ROOT.parent / 'rodada-042/prints-i'
WANTED = set(sys.argv[3:])
WORK = Path(os.environ.get('TUBE360_TEST_WORK') or tempfile.mkdtemp(prefix='tube360-keyboard-arabic-'))
PNG.mkdir(parents=True, exist_ok=True)
B = offscreen.prepare(ROOT, WORK)

# as teclas vêm do código (i18n.hpp / i18n_ar.hpp): quatro fileiras de dez
I18N = (ROOT / 'client/src/i18n.hpp').read_text()
I18N_AR = (ROOT / 'client/src/i18n_ar.hpp').read_text()
def rows(lang):
    if lang == 'ar':
        return [re.search(r'case Key::Keyboard%d: return "([^"]+)"' % n, I18N_AR).group(1) for n in range(1, 5)]
    col = {'en': 0, 'pt': 1, 'es': 2}[lang]
    return [re.findall(r'"([^"]*)"', re.search(r'X\(Keyboard%d, [^\n]*' % n, I18N).group(0))[col] for n in range(1, 5)]
ARABIC, LATIN = rows('ar'), rows('en')
assert all(len(r) == 10 for r in ARABIC[:3]) and ''.join(ARABIC[:3]).isalpha(), ARABIC


def typing(text, layout):
    """Teclas (XT_KEYS) que digitam `text` no teclado `layout`, a partir da célula (0, 0): cima/baixo/esquerda/direita e A em cada letra; o Y do controle digita o espaço."""
    keys, row, col = '', 0, 0
    for ch in text:
        if ch == ' ':
            keys += 'Y'
            continue
        target = next((r, c) for r, line in enumerate(layout) for c, k in enumerate(line) if k == ch)
        keys += ('D' if target[0] > row else 'U') * abs(target[0] - row) + ('R' if target[1] > col else 'L') * abs(target[1] - col) + 'A'
        row, col = target
    return keys


WORD = 'كتاب'          # "livro": ك ت ا ب -> ﻛﺘﺎﺏ (letras ligadas, o alef quebra a ligação)
LIGATURE = 'لا'        # lam-alef -> ﻻ
SHOTS = {}
CASES = []
def case(name, **kw): CASES.append((name, kw))


def text_ink(image):
    """O texto digitado na caixa de busca: recorte justo dos pixels claros e sem cor. O cursor é vermelho e a lupa fica fora da faixa;
    a interface em árabe espelha a caixa, então o que se compara é o desenho do texto, não a posição dele."""
    scale = image.width / 1280
    box = np.asarray(image.crop((round(196 * scale), round(112 * scale), round(1180 * scale), round(172 * scale)))).astype(int)
    mask = box.min(-1) > 150
    ys, xs = np.where(mask)
    assert len(xs), 'a caixa de busca está vazia'
    return mask[ys.min():ys.max() + 1, xs.min():xs.max() + 1]


def key_grid(image):
    scale = image.width / 1280
    return np.asarray(image.crop((round(136 * scale), round(200 * scale), round(790 * scale), round(448 * scale))))


def hint_lines(log):
    return [l.split('teclado: ', 1)[1] for l in log.splitlines() if l.startswith('teclado: ')]


def hint_row(image):
    """A dica do RB como está desenhada (a fileira acima de A/X/Menu/B): o log diz o estado, só os pixels dizem o que a tela mostra."""
    scale = image.width / 1280
    return np.asarray(image.crop((round(130 * scale), round(628 * scale), round(760 * scale), round(672 * scale))))


def shot(name, keys, lang='en', **kw):
    r = offscreen.shoot(ROOT, B, WORK, name, lang=lang, keys=keys, signed=False, XT_SCREEN='search', XT_SEARCH_TEXT='', **kw)   # XT_SEARCH_TEXT vazio: a bancada abre a busca com um texto de exemplo
    r['image'].save(PNG / f'teclado-{name}.png')
    return r


results = []
def done(name): results.append(name); print('ok', name, flush=True)


if __name__ == '__main__':
    def wanted(name): return not WANTED or name in WANTED

    # ---- (1) a dica diz o destino, em cada idioma, e o RB leva e volta
    expected = {  # idioma da interface: (dica no teclado do idioma, dica no outro teclado, teclas do outro)
        'en': ('Arabic keyboard', 'Latin keyboard', 'ar'), 'pt': ('Teclado árabe', 'Teclado latino', 'ar'), 'es': ('Teclado árabe', 'Teclado latino', 'ar'),
        'ar': ('لوحة لاتينية', 'لوحة عربية', 'en')}
    for lang, (own_hint, other_hint, other_keys) in expected.items():
        name = f'dica-{lang}'
        if not wanted(name): continue
        r = shot(name, ']]', lang=lang)       # RB duas vezes: vai e volta
        lines = hint_lines(r['log'])
        assert lines == [f'teclas={lang} dica={own_hint}', f'teclas={other_keys} dica={other_hint}', f'teclas={lang} dica={own_hint}'], (name, lines)
        before, after = shot(f'{name}-antes', '', lang=lang)['image'], shot(f'{name}-rb', ']', lang=lang)['image']
        assert (hint_row(before) != hint_row(after)).any(), (name, 'a dica desenhada não mudou com o RB')
        assert (hint_row(before) == hint_row(r['image'])).all(), (name, 'RB duas vezes não voltou à dica desenhada do começo')
        done(name)

    # ---- (2) RB em inglês/português/espanhol leva ao árabe; o texto digitado sai certo e a busca sai com ele
    for lang in ('en', 'pt', 'es'):
        name = f'digita-{lang}'
        if not wanted(name): continue
        keys = ']' + typing(WORD, ARABIC)
        r = shot(name, keys, lang=lang, ms=3200 + 300 * len(keys))
        assert hint_lines(r['log'])[-1].startswith('teclas=ar'), (name, hint_lines(r['log']))
        SHOTS[name] = r['image']
        done(name)
    if wanted('digita-en') and wanted('referencia-ar'):
        # a referência: o mesmo texto com a interface em árabe, sem trocar de teclado
        ref = shot('referencia-ar', typing(WORD, ARABIC), lang='ar', ms=3200 + 300 * len(typing(WORD, ARABIC)))
        assert hint_lines(ref['log'])[-1].startswith('teclas=ar'), hint_lines(ref['log'])
        for lang in ('en', 'pt', 'es'):
            mine = SHOTS.get(f'digita-{lang}')
            if mine is None: continue
            assert (key_grid(mine) == key_grid(ref['image'])).all(), (lang, 'as teclas árabes não são as mesmas da interface em árabe')
            a, b = text_ink(mine), text_ink(ref['image'])
            assert a.shape == b.shape and (a != b).mean() < .005, (lang, 'o árabe digitado não renderiza como na interface em árabe', a.shape, b.shape, int((a != b).sum()) if a.shape == b.shape else None)
            assert a.shape[1] < 80 * mine.width / 1280, (lang, 'só as 4 letras de "livro" deviam estar na caixa', a.shape)
            zoom = Image.new('RGB', (95 * 8 * 2 + 10, 40 * 8), (70, 70, 76))   # as 4 letras a 8x: interface em {lang} à esquerda, interface em árabe à direita
            for at, img in ((0, mine), (95 * 8 + 10, ref['image'])):
                zoom.paste(img.crop((1120, 122, 1215, 162)).resize((95 * 8, 40 * 8), Image.LANCZOS), (at, 0))
            zoom.save(PNG / f'teclado-zoom-{lang}.png')
        done('referencia-ar')

    # ---- (3) o texto digitado é só o que o usuário apertou: sem o RB o mesmo caminho digita latino, e a caixa fica diferente
    if wanted('sem-rb'):
        r = shot('sem-rb', typing('abc', LATIN), lang='en')
        assert hint_lines(r['log']) == ['teclas=en dica=Arabic keyboard'], hint_lines(r['log'])
        if 'digita-en' in SHOTS:
            assert text_ink(r['image']).shape != text_ink(SHOTS['digita-en']).shape
        done('sem-rb')

    # ---- (4) a busca dispara com o texto exato (o pedido que chega ao transporte da bancada) e a lista de resultados abre
    for lang, text in (('en', WORD), ('pt', LIGATURE + WORD), ('es', WORD + ' ' + WORD[:2])):
        name = f'busca-{lang}'
        if not wanted(name): continue
        keys = ']' + typing(text, ARABIC)
        r = shot(name, keys + 'S', lang=lang, ms=5000 + 300 * len(keys))
        queries = re.findall(r'search=1 .* query=(.*)', r['audit'])
        assert queries == [text], (name, queries, r['audit'])
        assert 'captura navegação: search' in r['log'], (name, r['log'][-800:])   # a lista de resultados abriu
        done(name)

    # ---- (5) em árabe o RB leva ao latino e o latino digita
    if wanted('ar-para-latino'):
        keys = ']' + typing('abc', LATIN)
        r = shot('ar-para-latino', keys, lang='ar', ms=3200 + 300 * len(keys))
        assert hint_lines(r['log'])[-1] == 'teclas=en dica=لوحة عربية', hint_lines(r['log'])
        done('ar-para-latino')

    # ---- (6) trocar o idioma com o outro teclado ligado: a busca volta ao teclado do idioma novo (em árabe, o árabe, e o RB leva ao latino)
    if wanted('troca-idioma'):
        from settings_nav import seq
        # na busca o RB vai ao árabe; B volta ao Início, esquerda vai ao trilho, desce até Configurações; Idioma com a seta esquerda (inglês -> árabe); B B e o trilho sobe até a busca
        keys = ']B' + 'L' + 'D' * 6 + 'A' + seq(5) + 'L' + 'BB' + 'U' * 5 + 'A'
        r = shot('troca-idioma', keys, lang='en', ms=3000 + 300 * len(keys))
        assert 'lang=ar' in r['settings'].split(), r['settings']
        assert hint_lines(r['log'])[-1] == 'teclas=ar dica=لوحة لاتينية', hint_lines(r['log'])
        done('troca-idioma')

    print('PASS keyboard-arabic', len(results), 'casos ->', PNG)
    if not os.environ.get('TUBE360_TEST_WORK'):
        shutil.rmtree(WORK, ignore_errors=True)
