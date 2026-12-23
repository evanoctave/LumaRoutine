# Engineering OS - top-level tasks.  Run `make help`.
#
# Nothing here needs root. Everything works offline once `make install` has been run once
# (it downloads four Python packages from PyPI into a private virtual environment).

PY      ?= python3
VENV    ?= .venv
VPY     := $(VENV)/bin/python
ENG     := $(VENV)/bin/eng
JOBS    ?= 2
LIBS_BUILD ?= build/libs

.DEFAULT_GOAL := help
.PHONY: help install serve status index validate links verify examples test test-libs test-platform \
        test-content check third-party backup clean distclean

help:
	@echo "Engineering OS"
	@echo ""
	@echo "  make install        create $(VENV) and install the eng CLI and the web app (editable)"
	@echo "  make serve          start the web app on http://127.0.0.1:8765"
	@echo "  make status         print the eng dashboard"
	@echo ""
	@echo "  make validate       check every content file against docs/CONVENTIONS.md"
	@echo "  make links          check internal Markdown links and knowledge-base wikilinks"
	@echo "  make verify         prove every challenge/lab: broken tree fails, reference solution passes"
	@echo "  make examples       build and test every textbook example"
	@echo "  make test-libs      build and test reusable-libraries (add SAN=1 for sanitizers)"
	@echo "  make test-platform  run the CLI and web-app test suites"
	@echo "  make test           validate + links + test-libs + test-platform"
	@echo "  make check          everything: test + examples + verify (slow)"
	@echo ""
	@echo "  make index          regenerate MASTER_INDEX.md and the challenge indexes"
	@echo "  make third-party    fetch third-party sources that are not vendored (FreeRTOS kernel)"
	@echo "  make backup         back up your progress database (eng backup create)"
	@echo "  make clean          remove build outputs"

$(VENV)/bin/python:
	$(PY) -m venv $(VENV)
	$(VPY) -m pip install --quiet --upgrade pip

install: $(VENV)/bin/python
	$(VPY) -m pip install --quiet -e engineering-cli
	@if [ -f training-platform/pyproject.toml ]; then $(VPY) -m pip install --quiet -e training-platform; fi
	$(VPY) -m pip install --quiet pytest
	@echo ""
	@echo "Installed. Try:  $(ENG) status   |   make serve   |   $(ENG) --help"
	@echo "Optional: add $(CURDIR)/$(VENV)/bin to your PATH, or: alias eng=$(CURDIR)/$(ENG)"

serve:
	$(ENG) serve --port 8765

status:
	$(ENG) status

index:
	$(PY) scripts/build_master_index.py
	@if [ -f scripts/build_arena_index.py ]; then $(PY) scripts/build_arena_index.py; fi
	@if [ -x $(ENG) ]; then $(ENG) index; fi

validate:
	$(PY) scripts/validate_content.py --quiet

links:
	$(PY) scripts/check_links.py

verify:
	$(PY) scripts/verify_challenges.py --all -j $(JOBS)

examples:
	$(PY) scripts/check_examples.py -j $(JOBS)

test-libs:
	cmake -S reusable-libraries -B $(LIBS_BUILD)$(if $(SAN),-san) $(if $(SAN),-DEOS_SANITIZERS=ON) > /dev/null
	cmake --build $(LIBS_BUILD)$(if $(SAN),-san) --parallel $(JOBS)
	ctest --test-dir $(LIBS_BUILD)$(if $(SAN),-san) --output-on-failure

test-platform:
	@if [ -x $(VPY) ]; then P=$(VPY); else P=$(PY); fi; \
	  for d in engineering-cli training-platform tests/platform; do \
	    if [ -d $$d/tests ] || [ -d $$d ] && ls $$d/test_*.py $$d/tests/test_*.py > /dev/null 2>&1; then \
	      echo "== pytest $$d"; ( cd $$d && $(CURDIR)/$$P -m pytest -q ) || exit 1; \
	    fi; \
	  done

test-content: validate links

test: test-content test-libs test-platform

check: test examples verify

third-party:
	bash scripts/fetch_third_party.sh

backup:
	$(ENG) backup create

clean:
	rm -rf build
	find . -name __pycache__ -type d -not -path './.venv/*' -not -path './third_party/*' -prune -exec rm -rf {} +
	find . -name .pytest_cache -type d -not -path './.venv/*' -prune -exec rm -rf {} +

distclean: clean
	rm -rf $(VENV)
