"""Keep the earlier inferred clients on the actual private candidate."""
from pathlib import Path
import sys

sys.path.insert(0,str(Path(__file__).resolve().parent.parent/'action-rebinding'))
from clients import historical, layered, independent, observed, limits, additional, stops, v

stops.reproduce(row for row in historical() if row[0]=='trial')
stops.reproduce(row for row in layered() if row[0]=='trial')
stops.reproduce(('trial',*row) for row in [*independent(),*observed(),*limits(),*additional()])
