#!/usr/bin/env python3
"""Limpeza da bancada P no console (Aurora na tela inicial). Apaga SÓ p60-config.txt e youtube299.mp4, arquivos que a bancada criou.
Nunca apaga logs (default.log é o do lançador do app e do relatório de erro) nem default.xex: os dois voltam pelo
ftp-instalar.py da pasta de backup feita no passo 1 do roteiro.
Uso: ftp-limpar.py </Hdd1/Games/Pasta> [--ip IP]"""
import ftplib, os, sys
PERMITIDOS = ('p60-config.txt', 'youtube299.mp4')
argv = sys.argv[1:]; ip = '192.168.101.39'
if '--ip' in argv:
    i = argv.index('--ip'); ip = argv[i + 1]; del argv[i:i + 2]
if len(argv) != 1: sys.exit(__doc__)
f = ftplib.FTP(); f.connect(ip, 21, timeout=90); f.login('xboxftp', open(os.path.expanduser('~/.xbox_ftp_pass')).read().strip())
f.cwd(argv[0].rstrip('/'))
for name in PERMITIDOS:
    try: f.delete(name); print('apagado', name)
    except ftplib.error_perm: print('ja ausente', name)
print(sorted(f.nlst()))
