"""Teclas para navegar nas Configurações por seções (LB/RB trocam a seção, cima/baixo andam dentro dela).

Os ids são os índices históricos das linhas (0 conta, 1 vídeos por linha, 2 qualidade, 3 som, 4 sincronia, 5 idioma,
6 timer, 7 Shorts, 8 relatórios, 9 saída, 10 áudio, 11 texto grande, 12 encaixe, 13 caixas de som, 14 atualizações,
15 SponsorBlock, 16 apagar histórico, 17 apagar lista, 18 volume, 19 live com atraso mínimo, 20 celular como controle, 21 ícones dos botões, 22 teclado da busca, 23 formato da tela, 24 letra sincronizada, 25 DeArrow, 26 luz ambiente, 27 prévia animada, 28 volume estável, 29 transição entre faixas, 30 qualidade do áudio da Música). O auto-teste (`python3 tests/settings_nav.py`) confere SECTIONS contra a lista REAL
de `settings_ui::sections()` em client/src/ui_settings.hpp: linha nova no app sem atualizar aqui reprova ele, em vez de fazer outros testes alternarem a opção errada."""
import pathlib
import re
SECTIONS = [[0], [2, 9, 12, 10, 15, 25, 26, 27, 7, 23], [3, 4, 13, 18, 24, 28, 29, 30], [5, 1, 11, 21, 22], [6], [8, 16, 17, 20], [14]]


def app_sections(header=None):
    """As seções de verdade, lidas do header do app (a ordem dentro da seção é a da tela)."""
    header = header or pathlib.Path(__file__).resolve().parents[1] / 'client/src/ui_settings.hpp'
    text = header.read_text()
    body = text.split('sections() {', 1)[1].split('return all;', 1)[0]
    return [[int(n) for n in re.findall(r'\d+', m)] for m in re.findall(r'K::Sec\w+,\s*\{([^}]*)\}', body)]


def _where(row):
    for s, rows in enumerate(SECTIONS):
        if row in rows:
            return s, rows.index(row)
    raise ValueError(row)


def seq(*steps, start=0, inside=False):
    """Cada passo é um id de linha (vai até ela) ou um texto de teclas cru (ex.: 'RRR'). Começa na linha `start`, com o foco
    na coluna de seções (inside=False): para chegar a uma linha, LB/RB trocam a seção, A entra nela (uma vez) e cima/baixo
    andam dentro. Depois de entrar, LB/RB seguem trocando de seção sem sair de dentro."""
    keys, here = '', start
    for step in steps:
        if isinstance(step, str):
            keys += step
            continue
        s0, i0 = _where(here)
        s1, i1 = _where(step)
        if s1 != s0:
            keys += (']' if s1 > s0 else '[') * abs(s1 - s0)
            i0 = 0
        if not inside:
            keys += 'A'
            inside = True
        keys += ('D' if i1 > i0 else 'U') * abs(i1 - i0)
        here = step
    return keys


if __name__ == '__main__':
    assert SECTIONS == app_sections(), ('settings_nav.SECTIONS difere de settings_ui::sections()', SECTIONS, app_sections())
    assert seq(5) == ']]]A' and seq(8) == ']]]]]A'
    assert seq(2) == ']A' and seq(7) == ']ADDDDDDDD' and seq(0) == 'A'
    assert seq(7, 'R', 8, 'R') == ']ADDDDDDDDR]]]]R' and seq(14) == ']]]]]]A' and seq(18) == ']]ADDD'
    assert seq(2, 'RR', 9, 'R') == ']ARRDR' and seq(24) == ']]ADDDD'
    assert seq(26) == ']ADDDDDD' and seq(27) == ']ADDDDDDD' and seq(28) == ']]ADDDDD' and seq(29) == ']]ADDDDDD' and seq(30) == ']]ADDDDDDD'
    assert seq(22) == ']]]ADDDD' and seq(23) == ']ADDDDDDDDD' and seq(25) == ']ADDDDD'
    print('settings_nav: ok')
