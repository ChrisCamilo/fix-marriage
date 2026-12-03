# caminhos.py -- como as ferramentas de tools/ se acham umas as outras.
#
# As ferramentas moram em subpastas por ideia (cabecalho/, escapes/, jm/,
# anchor/...) e se importam entre pastas. Cada script poe tools/ no sys.path e
# importa este modulo, que acrescenta todas as subpastas e da a raiz do
# repositorio -- assim um script pode mudar de pasta sem quebrar quem o importa:
#
#   sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); import caminhos
#
#   TOOLS  a pasta tools/
#   RAIZ   a raiz do repositorio (onde estao o MP4, o index.txt e o patches.txt)
import os, sys

TOOLS = os.path.dirname(os.path.abspath(__file__))
RAIZ = os.path.dirname(TOOLS)
for _d in sorted(os.listdir(TOOLS)):
    _p = os.path.join(TOOLS, _d)
    if os.path.isdir(_p) and not _d.startswith(('_', '.')) and _p not in sys.path:
        sys.path.append(_p)
