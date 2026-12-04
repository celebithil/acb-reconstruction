# =============================================================================
# re_acb — root Makefile
#
# Thin wrapper: the real work lives in build.sh, and each port
# keeps its own Makefile. This file adds the packaging recipes.
#
#   make            build every canonical target (delegates to ./build.sh)
#   make check      rebuild and verify the release anchors
#   make dist       git archive a clean tarball of the tree
#   make dist-verify  list what the tarball would contain, with sizes
#   make clean      remove the built binaries from the working tree
#   make pins       print the release md5 anchors
# =============================================================================

SHELL := /bin/bash
.DEFAULT_GOAL := all

# Version stamp for the tarball: calendar date + short hash (never a moving tag).
VERSION := $(shell date +%Y%m%d)-$(shell git rev-parse --short HEAD 2>/dev/null || echo nogit)
DISTDIR := dist
TARBALL := $(DISTDIR)/re_acb-$(VERSION).tar.gz

PORTS := port/v0_ac port/v101a_acb port/v102c_acb port/v108b_acb port/v113b_acb \
         port/v117a_acb port/v123c_acb port/v129b_acb port/v200c_acb

.PHONY: all build check dist dist-verify clean pins

all build:
	./build.sh

check:
	@./build.sh

pins:
	@for f in port/v101a_acb/acb port/v102c_acb/acb port/v108b_acb/acb port/v113b_acb/acb \
	          port/v117a_acb/acb port/v123c_acb/acb port/v129b_acb/acb port/v200c_acb/acb; do \
	  if [ -f "$$f" ]; then printf '%-20s %s\n' "$$f" "$$(md5sum $$f | cut -d' ' -f1)"; \
	  else printf '%-20s MISSING\n' "$$f"; fi; done

clean:
	@for d in $(PORTS); do $(MAKE) -s -C $$d clean 2>/dev/null || true; done
	@rm -f port/v0_ac/ac-clang port/v0_ac/ac-64 port/v0_ac/ac-64-clang \
	       port/v0_ac/ac-16 port/v0_ac/ac-16-clang
	@echo "cleaned built binaries (sources untouched)"

# ---------------------------------------------------------------------------
# dist: a tarball built from tracked files only, so the release never contains
# an accidental uninspected inclusion (build.sh is tracked; the built binaries,
# wine/qemu scratch, and .work-* dirs are not).
# ---------------------------------------------------------------------------
dist:
	@git diff --quiet || { echo "dist: working tree has uncommitted changes — commit or stash first" >&2; exit 1; }
	@mkdir -p $(DISTDIR)
	git archive --format=tar.gz --prefix=re_acb-$(VERSION)/ -o $(TARBALL) HEAD
	@echo "wrote $(TARBALL)  ($$(du -h $(TARBALL) | cut -f1))"
	@echo "manifest: $(DISTDIR)/re_acb-$(VERSION).files.txt"
	@git archive --format=tar HEAD | tar -tf - | sort > $(DISTDIR)/re_acb-$(VERSION).files.txt
	@wc -l < $(DISTDIR)/re_acb-$(VERSION).files.txt | xargs echo "tracked files in tarball:"

# core.quotePath=false is load-bearing: with the default quoting, a path that
# needs escaping is printed as "materials/cosci/<odd name>", and awk -F/ then
# yields a first field of `"materials` - a phantom top-level entry with 0 bytes
# beside the real one.  (Measured: the table printed both.)
dist-verify:
	@echo "top-level tracked volume by directory (what the tarball carries):"
	@for d in $$(git -c core.quotePath=false ls-files | awk -F/ '{print $$1}' | sort -u); do \
	  b=$$(git -c core.quotePath=false ls-files "$$d" | tr '\n' '\0' | xargs -0 stat -c %s 2>/dev/null | awk '{s+=$$1} END{print s+0}'); \
	  printf '  %-16s %s\n' "$$d" "$$b"; done
