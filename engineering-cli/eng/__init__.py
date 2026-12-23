"""Engineering OS command line and shared core.

``eng.core`` is the library (content index, user-state database, spaced repetition, grading,
challenge runner, mastery rules). ``eng.commands`` holds one module per ``eng`` sub-command.
The web application (``engos_web``) imports ``eng.core`` and nothing else from here.
"""

__version__ = "0.1.0"
