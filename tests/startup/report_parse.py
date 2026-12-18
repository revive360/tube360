"""O relatório de erro do launcher com a rede iniciada junto do boot (B1/B2 da revisão): `info tls.first-request` nunca vira checkpoint, e um
`error tls.first-request` de worker não tira a culpa da etapa que ficou aberta. Usa o launcher_reports.hpp de produção.
Uso: report_parse.py <pasta de trabalho> [raiz da árvore]"""
import json
import re
import subprocess
import sys
from pathlib import Path
ROOT=Path(sys.argv[2]).resolve() if len(sys.argv)>2 else Path(__file__).resolve().parents[2]
SRC=Path(__file__).resolve().parents[2]
work=Path(sys.argv[1]).resolve();work.mkdir(parents=True,exist_ok=True)
report=work/'report'
subprocess.run(['c++','-std=c++20','-I'+str(ROOT/'client/src'),'-I'+str(SRC/'client/third_party'),str(SRC/'tests/reddit/boot_report.cpp'),str(SRC/'client/build/yt/libtube360-update-core.a'),
                str(SRC/'client/build/yt/tls/library/libmbedcrypto.a'),'-o',str(report)],check=True)
def run(name,log):
    folder=work/name;folder.mkdir(exist_ok=True)
    (folder/'session.txt').write_text('open\nbegin\napp_started=1\nversion=0.4.4 build=1\n');(folder/'boot-app.log').write_text(log)
    return json.loads(subprocess.check_output([str(report),str(folder)]))['error'].strip()
head='boot app #0001 +1ms begin entry path=x\nboot app #0002 +100ms begin fonts.atlas load\n'
# B2: o worker escreve em `info`; o texto não pode parecer um begin, nem o nome do passo virar "kind=API;"
got=run('b2-info-begin-in-detail',head+'boot app #0003 +110ms begin settings.layout x\nboot app #0004 +111ms info tls.first-request begin kind=API; URL, tokens and cookies omitted\n')
assert got=='startup.incomplete last checkpoint: settings.layout',got
got=run('b2-new-text',head+'boot app #0003 +110ms begin settings.layout x\nboot app #0004 +111ms info tls.first-request state=started kind=API; URL\n')
assert got=='startup.incomplete last checkpoint: settings.layout',got
# B1: rede fora, o worker falha enquanto o boot está em audio.init (trava real)
got=run('b1-network-error-during-boot',head+'boot app #0003 +110ms error tls.first-request curl=7 HTTP=0 failure=network cert_flags=00000000\nboot app #0004 +120ms end fonts.atlas ready\nboot app #0005 +130ms begin audio.init PCM\n')
assert got=='startup.incomplete last checkpoint: audio.init',got
# B1-bis: a etapa que trava já estava ABERTA quando o worker falhou (ordem real sem rede: fonts.atlas > display.fonts > settings.layout > erro de TLS)
got=run('b1bis-open-before-error','boot app #0001 +1ms begin entry path=x\nboot app #0002 +100ms begin fonts.atlas load\nboot app #0003 +101ms begin display.fonts extent=1280x720\nboot app #0004 +102ms begin settings.layout extent=1280x720\nboot app #0005 +110ms info tls.first-request state=started kind=API\nboot app #0006 +120ms error tls.first-request curl=7 HTTP=0 failure=network cert_flags=00000000\n')
assert got=='startup.incomplete last checkpoint: settings.layout',got
# uma abertura anterior que travou não conta para a seguinte
got=run('b1bis-previous-run-hung','boot app #0001 +1ms begin entry path=x\nboot app #0002 +100ms begin gpu.engines x\nboot app #0001 +1ms begin entry path=x\nboot app #0002 +100ms begin fonts.atlas load\nboot app #0003 +110ms error tls.first-request curl=7 HTTP=0 failure=network cert_flags=00000000\nboot app #0004 +120ms end fonts.atlas ready\n')
assert got=='network.tls',got
# o mesmo erro sem etapa aberta depois dele continua sendo o erro do relatório
got=run('b1-control-error-with-nothing-open',head+'boot app #0003 +110ms error tls.first-request curl=7 HTTP=0 failure=network cert_flags=00000000\nboot app #0004 +120ms end fonts.atlas ready\n')
assert got=='network.tls',got
# regra literal: nenhum worker de TLS grava begin/end no boot_log
https=(SRC/'client/src/yt/https.cpp').read_text()
for m in re.finditer(r'boot_event\(([^,]+),"tls\.first-request"',https):
    assert '"begin"' not in m.group(1) and '"end"' not in m.group(1),m.group(0)
print('PASS report parse (B1, B2) and tls.first-request phase')
