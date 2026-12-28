# The online high score list: every machine's Makefile includes this file.
#   make SCORES=192.168.1.20         the address of the computer with server/scores.py (:port, else 6560)
# Or write the address once into the file scores.local next to this one (not in git); then a plain `make` and the
# Retro Workbench use it too. Without an address the game needs no network and no network library.
SCORES ?= $(shell cat $(TOP)/scores.local 2>/dev/null)
SCORES := $(strip $(SCORES))
SCORES_TEXT := $(if $(SCORES),\043define SCORES_HOST "$(SCORES)$(if $(findstring :,$(SCORES)),,:6560)",/* no online scores */)
$(shell mkdir -p build && printf '$(SCORES_TEXT)\n' > build/scores_host.new && \
    { cmp -s build/scores_host.new build/scores_host.h || cp build/scores_host.new build/scores_host.h; })
