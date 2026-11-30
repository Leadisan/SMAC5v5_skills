from .locking import ReleaseGate
from .edgecommit import EdgeCommit
def controller(name):return EdgeCommit(name) if name.startswith('edgecommit_') else ReleaseGate(name)
