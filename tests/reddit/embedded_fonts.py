"""Fontes embutidas como reserva (app de PC): o TTF ao lado vale primeiro, e só faltando ou inválido entra a cópia do executável.

Uso: embedded_fonts.py PASTA_DE_EVIDENCIA. Cada caso roda o tube360 real, offscreen, com uma pasta de assets própria e tira uma captura."""
import os
from pathlib import Path
import shutil
import subprocess
import sys
from PIL import Image, ImageChops

ROOT = Path(__file__).resolve().parents[2]
base = Path(sys.argv[1]).resolve()
base.mkdir(parents=True, exist_ok=True)
assets_src = ROOT / 'client/assets'


def run(name, lang='pt', inter=None, arabic=None, sidecar=None, embedded=True):
    """inter/arabic: copiar os TTF verdadeiros? sidecar: {nome: bytes} escritos por cima. Retorna (código, captura, boot log)."""
    folder = base / name
    shutil.rmtree(folder, ignore_errors=True)
    assets = folder / 'assets'
    assets.mkdir(parents=True)
    (assets / 'settings.txt').write_text(f'lang={lang}\nsound=tv\n')
    for pattern, wanted in (('inter-*.ttf', inter), ('noto-sans-arabic-*.ttf', arabic)):
        if wanted:
            for font in assets_src.glob(pattern):
                shutil.copy(font, assets)
    for file, data in (sidecar or {}).items():
        (assets / file).write_bytes(data)
    (folder / 'error.txt').write_text('network')
    shot = folder / 'screen.ppm'
    env = {k: v for k, v in os.environ.items() if not k.startswith('XT_')}
    env.update(HOME=str(folder), XDG_CACHE_HOME=str(folder / 'cache'), SDL_VIDEO_DRIVER='offscreen', SDL_AUDIO_DRIVER='dummy', XT_CAST_DISABLE='1',
               XT_ASSETS=str(assets), XT_YT_REPLAY=str(folder), XT_SHOT=str(shot), XT_SHOT_MS='1000', XT_KEYS='B' if not embedded and not inter else '')
    if not embedded:
        env['XT_NO_EMBEDDED_FONTS'] = '1'
    result = subprocess.run([str(ROOT / 'client/build/tube360')], cwd=folder, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=30)
    (folder / 'stdout.log').write_bytes(result.stdout)
    log = (assets / 'boot-app.log').read_text() if (assets / 'boot-app.log').exists() else ''
    image = None
    if shot.exists():
        image = Image.open(shot).convert('RGB')
        image.save(folder / 'screen.png')
        shot.unlink()
    return result.returncode, image, log


def same(a, b):
    return a.size == b.size and ImageChops.difference(a, b).getbbox() is None


def reads(log, file):
    line = next(l for l in log.splitlines() if 'end fonts.read' in l and f'file={file} ' in l)
    return 'embedded=1' in line


code, reference, log = run('with-files', inter=True, arabic=True)
assert code == 0 and reference and not any(reads(log, f'inter-{w}.ttf') for w in (300, 400, 600, 700)), (code, log[-800:])
print('PASS reference: TTFs beside the app, nothing embedded is used', flush=True)

code, image, log = run('no-files')
assert code == 0 and image and same(reference, image), (code, log[-800:])
assert all(reads(log, f'inter-{w}.ttf') for w in (300, 400, 600, 700)) and 'error fonts.header' not in log and 'error startup.fail' not in log
print('PASS no TTF beside the app: starts on the embedded Inter, screen identical to the one with the files', flush=True)

code, image, log = run('no-files-no-fallback', embedded=False)
assert code == 1 and 'error startup.fail' in log and 'inter-400.ttf, inter-600.ttf, inter-700.ttf, inter-300.ttf' in log, (code, log[-800:])
print('PASS calibration: with the embedded copy disabled the same folder ends in the missing-fonts error screen', flush=True)

# O arquivo ao lado tem prioridade: um TTF válido e diferente (a Inter 700 no lugar da 400) muda a tela e não é lido como reserva.
bold = (assets_src / 'inter-700.ttf').read_bytes()
code, image, log = run('sidecar-wins', inter=True, arabic=True, sidecar={'inter-400.ttf': bold})
assert code == 0 and image and not same(reference, image) and not reads(log, 'inter-400.ttf'), (code, log[-800:])
print('PASS a valid TTF beside the app wins over the embedded one (screen differs, embedded=0)', flush=True)

# Inválido (cabeçalho errado) conta como ausente: entra a reserva e a tela volta a ser a de referência.
code, image, log = run('invalid-sidecar', arabic=True, inter=True, sidecar={'inter-400.ttf': b'not a font' * 20})
assert code == 0 and image and same(reference, image) and reads(log, 'inter-400.ttf') and not reads(log, 'inter-600.ttf'), (code, log[-800:])
print('PASS an invalid TTF beside the app is replaced by the embedded one, the other three files stay in use', flush=True)

# Árabe: sem os Noto ao lado a interface em árabe usa a reserva e desenha como com os arquivos; sem reserva a tela é outra.
code, arabic_files, _ = run('ar-with-files', lang='ar', inter=True, arabic=True)
assert code == 0 and arabic_files
code, image, log = run('ar-no-noto', lang='ar', inter=True)
assert code == 0 and image and same(arabic_files, image) and 'fonte embutida: noto-sans-arabic-' in (base / 'ar-no-noto/stdout.log').read_text(errors='replace') + log, (code, log[-500:])
code, bare, _ = run('ar-no-noto-no-fallback', lang='ar', inter=True, embedded=False)
assert code == 0 and bare and not same(arabic_files, bare)
print('PASS Arabic interface without the Noto files draws like the one with them; without the embedded copy it does not', flush=True)
