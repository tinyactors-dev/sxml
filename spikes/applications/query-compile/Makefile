SXML_SRC ?= ../../..
SXML_BUILD ?= $(CURDIR)/build/sxml
CMAKE ?= cmake
JOBS ?= 4
SXML_ENGINE ?= $(SXML_BUILD)/apps/sxml

.PHONY: setup frontend demo demo-reference check check-reference
setup:
	$(CMAKE) -S $(SXML_SRC) -B $(SXML_BUILD) -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Release -DSXML_BUILD_TESTS=OFF -DCMAKE_C_STANDARD_LIBRARIES=-lm
	$(CMAKE) --build $(SXML_BUILD) --target sxml_cli -j $(JOBS)
	$(MAKE) frontend
frontend:
	mkdir -p build
	$(SXML_ENGINE) xquery --method=text --param=family=ast --param=root=file://$(abspath $(SXML_SRC))/ compiler/enum-names.xq > build/argv_names.h
	$(SXML_ENGINE) xquery --method=text --param=family=ir --param=root=file://$(abspath $(SXML_SRC))/ compiler/enum-names.xq > build/ir_names.h
	@set -e; bridge=$$(mktemp build/frontend.XXXXXX); trap 'rm -f "$$bridge"' EXIT; \
	$(CC) -Ibuild -std=c17 -O2 -Wall -Wextra -Werror -I$(SXML_SRC)/src -I$(SXML_SRC)/include \
	  -I$(SXML_BUILD)/generated -I$(SXML_SRC)/third_party/tree-sitter/lib/include \
	  -I$(SXML_SRC)/third_party/mpdecimal/libmpdec frontend.c portable/regex_export.c portable/grapheme_export.c \
	  portable/application_properties.c $(SXML_SRC)/src/system_property_table.c $(SXML_BUILD)/libsxml.a \
	  $(SXML_BUILD)/grammars/*.a $(SXML_BUILD)/third_party/mpdecimal/*.a \
	  $(SXML_BUILD)/third_party/libsxml_tree_sitter.a -lm -o "$$bridge"; mv "$$bridge" build/frontend
demo:
	./sxml compile ../sitemap-link-checker --target all --out build/site-links
	node --input-type=module -e 'import {run} from "./build/site-links/app.mjs"; console.log(run({keys:["/"],source:"/",links:[{at:1,href:"/missing",target:"/missing"}]}));'
demo-reference:
	./compile-reference examples/unresolved.xq --out build/citations
	$(CC) -std=c17 -O2 -Ibuild/citations host.c build/citations/libquery.a -lexpat -o build/citations/run
check:
	compiler/tests/bootstrap.sh
check-reference:
	python3 test.py
.PHONY: check-sequences
check-sequences:
	python3 compiler/tests/sequences.py

.PHONY: check-navigation
check-navigation:
	python3 compiler/tests/navigation.py

.PHONY: check-map-storage
check-map-storage:
	python3 compiler/tests/map-storage.py

.PHONY: check-prototypes
check-prototypes:
	python3 portable/tests/check.py
	python3 portable/tests/checked_stateful.py --frontend auto

.PHONY: check-globals
check-globals:
	python3 compiler/tests/globals.py

.PHONY: check-stylesheet-parameters
check-stylesheet-parameters:
	python3 portable/tests/stylesheet_parameters.py
	python3 compiler/tests/static-parameters.py

.PHONY: check-string-search
check-string-search:
	python3 compiler/tests/string-search.py

.PHONY: check-clock
check-clock:
	python3 portable/tests/evaluation_clock.py

.PHONY: check-case-mapping
check-case-mapping:
	python3 compiler/tests/case-mapping.py

.PHONY: check-errors
check-errors:
	python3 compiler/tests/errors.py

.PHONY: check-decimals
check-decimals:
	python3 compiler/tests/decimal-division.py

.PHONY: check-qnames
check-qnames:
	python3 compiler/tests/qname-scopes.py

.PHONY: check-float-lexical
check-float-lexical:
	python3 compiler/tests/float-lexical.py

.PHONY: check-float-text
check-float-text:
	python3 compiler/tests/float-text.py

.PHONY: check-documents
check-documents:
	python3 compiler/tests/packaged-documents.py

.PHONY: check-binary
check-binary:
	python3 compiler/tests/binary.py
