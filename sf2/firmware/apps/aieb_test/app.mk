# aieb_test: portable tests + SF2-specific tests
APP_DIRS += tests tests/sf2

# The full test set no longer fits into the 64 KB eSRAM at -O0 (ARINC 429 IP tests added):
# -Og keeps the code debuggable and roughly halves its size.
OPT := -Og
