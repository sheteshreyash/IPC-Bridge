CORE = ../../firmware/stm32/cubeide_projects/sprint5-realtime-integration/Core
SOURCE = $(CORE)/Src/attitude_estimator.c
HEADER = $(CORE)/Inc/attitude_estimator.h

.PHONY: all test bundle
all: build/pose.so

build/pose.so: pose.c $(SOURCE) $(HEADER) Makefile
	mkdir -p build
	$(CC) -std=c11 -Wall -Wextra -Werror -O2 -fPIC -shared -I$(CORE)/Inc pose.c $(SOURCE) -lm -o $@.tmp
	mv $@.tmp $@

test: all
	python3 -B -m unittest -v

# Small source-only bundle. Build natively on the Nano.
bundle:
	mkdir -p build
	tar -czf build/sprint7.tar.gz -C ../.. LICENSE docs/sprint_notes/sprint7/sprint7.md docs/sprint_notes/sprint7/base.png docs/sprint_notes/sprint7/preview.png docs/sprint_notes/sprint7/release-replay.png \
	    firmware/stm32/cubeide_projects/sprint5-realtime-integration/Core/Src/attitude_estimator.c \
	    firmware/stm32/cubeide_projects/sprint5-realtime-integration/Core/Inc/attitude_estimator.h \
	    $(addprefix IPC-Bridge-Web/dashboard/,Makefile pose.c server.py test_dashboard.py test_viewer.cjs index.html style.css app.js model.js viewer.js)
