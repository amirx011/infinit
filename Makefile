SHELL := /usr/bin/bash
.PHONY: all core test harness linux android install uninstall clean

all: core

core:
	./scripts/common/build_core.sh

test:
	./scripts/common/run_tests.sh

harness:
	python3 scripts/run_all_harnesses.py

linux:
	./scripts/linux/build_linux.sh

android:
	./scripts/android/build_android.sh

install:
	./scripts/linux/install_linux.sh

uninstall:
	./scripts/linux/uninstall_linux.sh

clean:
	rm -rf core/build core/build-android
	cd app && flutter clean || true
