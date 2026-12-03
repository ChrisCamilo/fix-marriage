# jm.py -- onde mora o JM reconstruido (docs/BIBLIOTECAS.md).
#
# O JM 19.1 com o tools/jm/jm_mbinfo.patch, montado pelo tools/jm/monta_jm.sh, fica
# FORA do repositorio e fora do %TEMP% (o scratchpad ja apagou um): na pasta
# da variavel de ambiente JM_DIR, ou em ~/tools/jm. So tres arquivos:
#   ldecod.exe        RelWithDebInfo, sem traco: o JM_MBINFO=<arquivo> por MB
#   ldecod_traco.exe  Release com TRACE=1: o trace_dec.txt do jm_trace.py
#   decoder.cfg       o do proprio JM, copiado para a pasta de cada decodificacao
import os

DIR = os.environ.get('JM_DIR') or os.path.join(os.path.expanduser('~'), 'tools', 'jm')
LDEC = os.path.join(DIR, 'ldecod.exe')
LDEC_TRACO = os.path.join(DIR, 'ldecod_traco.exe')
CFG = os.path.join(DIR, 'decoder.cfg')

if not os.path.exists(LDEC):
    raise SystemExit('JM nao encontrado em %s -- montar com tools/jm/monta_jm.sh ou apontar JM_DIR '
                     '(docs/BIBLIOTECAS.md)' % DIR)
