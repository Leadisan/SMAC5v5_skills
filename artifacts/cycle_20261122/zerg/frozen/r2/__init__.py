from .fitted import Choice
from .finish import Finisher
def controller(name):return Choice(name) if name.startswith('clean_') else Finisher(name)
