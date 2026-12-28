#!/usr/bin/env bash
#
# Every gate, in one command.
#
#   tools/check.sh          run every gate, then report what failed
#   tools/check.sh format   run one gate by name
#   tools/check.sh test coverage   run these gates, in this order, in one run
#
# Every gate runs even when an earlier one fails, so one run tells you
# everything that is wrong rather than only the first thing.
#
# This is the same script CI runs, so a green run here means the same thing as
# a green run there, except for coverage: gcov on Linux and llvm-cov on macOS
# count lines a little differently, and the CI number is the one that counts.

set -o pipefail

COVERAGE_FLOOR=95

# Formatters disagree between versions, so the version is pinned and checked.
# Apple ships 21, Ubuntu ships 18, and they format this tree differently. A
# format gate that says different things in different places is worse than no
# format gate. Install it with:
#   python3 -m pip install --break-system-packages clang-format==23.1.8
CLANG_FORMAT_VERSION=23.1.8
# The Node the web page is built and tested with, the same as CI uses.
NODE_VERSION=24.21.0
# The most static RAM the image may take, in bytes, out of the 124,580 the
# linker has. The image took 114,292 when this was set, so about 2 KB can be
# added before someone has to decide that it is worth it.
STATIC_RAM_LIMIT=116736

cd "$(dirname "$0")/.." || exit 1

# The build platform installs a PlatformIO core of its own, and asks for it
# with no upper limit on the version. It is held to the version this tree is
# built with: 6.2.0.post1 refuses the platform on a clean machine, part way
# through the build, and removes it.
export UV_CONSTRAINT="$PWD/tools/pio-constraints.txt"

# Find a clang-format that is the pinned version, and only that version. Every
# match on PATH is tried, not just the first, because a different version
# earlier on PATH must not hide the right one further along.
find_clang_format() {
  local c
  while IFS= read -r c; do
    if "$c" --version 2>/dev/null | grep -q "$CLANG_FORMAT_VERSION"; then
      echo "$c"
      return
    fi
  done < <(type -aP clang-format "clang-format-${CLANG_FORMAT_VERSION%%.*}")
  echo ""
}

# Apple's clang writes coverage data that only llvm-cov can read.
gcov_executable() {
  if [ "$(uname)" = "Darwin" ]; then
    echo "xcrun llvm-cov gcov"
  else
    echo "gcov"
  fi
}

failed=0
run() {
  local name="$1"
  shift
  printf '\n== %s\n' "$name"
  if "$@"; then
    printf '   ok\n'
  else
    printf '   FAILED\n'
    failed=1
  fi
}

gate_build() {
  # Our own objects are removed first. A compiler only warns about what it
  # actually compiles, so an incremental build reports nothing and a warning
  # gate built on one can never fire.
  rm -rf .pio/build/ats125/src

  local log
  log=$(mktemp)
  pio run -e ats125 >"$log" 2>&1
  local rc=$?
  tail -3 "$log"

  if [ "$rc" -ne 0 ]; then
    grep -iE 'error' "$log" | head -20
    rm -f "$log"
    return 1
  fi

  # Warnings from our own sources are failures. The framework headers trip
  # -Wshadow in their own code and there is nothing useful to do about that,
  # so only src/ counts.
  if grep -E '^src/' "$log" | grep -i warning; then
    printf '   warnings in src/, listed above\n'
    rm -f "$log"
    return 1
  fi
  rm -f "$log"
  return 0
}

# Where the per test coverage files are kept, so one run of the suite serves
# both the test gate and the coverage gate.
COVERAGE_DIR=""

# Run every test folder on its own and keep each one's coverage.
#
# PlatformIO builds a separate binary per folder and each build overwrites the
# .gcda files rather than adding to them, so reading them once at the end
# reports only whichever folder ran last. Each is saved as it goes and merged
# afterwards.
#
# Both gates call this and it only does the work once per invocation.
run_suite() {
  if [ -n "$COVERAGE_DIR" ]; then
    return "$SUITE_RESULT"
  fi
  COVERAGE_DIR=$(mktemp -d) || {
    echo "   could not make a working directory"
    COVERAGE_DIR=""
    return 1
  }
  SUITE_RESULT=0
  COVERAGE_RESULT=0
  SUITE_COUNT=0

  local gcov t
  gcov=$(gcov_executable)
  for t in test/test_*; do
    [ -d "$t" ] || continue
    t=$(basename "$t")
    SUITE_COUNT=$((SUITE_COUNT + 1))
    rm -rf .pio/build/native
    if ! pio test -e native -f "$t" 2>&1 | tail -4; then
      SUITE_RESULT=1
      continue
    fi
    # Coverage collection failing is not a test failure. Keeping them apart
    # stops the test gate reporting red when every test passed.
    # core/, the screen state builders, which touch no driver, the tuner's
    # byte decode and the web reply times, all built into the native tests.
    if ! gcovr --gcov-executable "$gcov" --root . --filter 'src/core/' \
               --filter 'src/screen_[a-z_]*state\.cpp' \
               --filter 'src/drivers/tef668x_decode\.c' \
               --filter 'src/reply_times\.cpp' \
               --json "$COVERAGE_DIR/$t.json" .pio/build/native >/dev/null 2>&1; then
      echo "   could not read coverage for $t"
      COVERAGE_RESULT=1
    fi
  done

  if [ "$SUITE_COUNT" -eq 0 ]; then
    echo "   no test folders were found, so nothing ran"
    SUITE_RESULT=1
  fi
  return "$SUITE_RESULT"
}

gate_test() {
  run_suite
}

gate_coverage() {
  run_suite || {
    echo "   the tests did not all pass, so coverage means nothing"
    return 1
  }
  if [ "$COVERAGE_RESULT" -ne 0 ]; then
    echo "   coverage could not be collected for every test"
    return 1
  fi

  local args=() f
  for f in "$COVERAGE_DIR"/*.json; do
    [ -f "$f" ] || continue
    args+=(--add-tracefile "$f")
  done
  if [ ${#args[@]} -eq 0 ]; then
    echo "   no coverage was produced"
    return 1
  fi

  gcovr "${args[@]}" --fail-under-line "$COVERAGE_FLOOR" 2>&1 | tail -30
  return ${PIPESTATUS[0]}
}

gate_analysis() {
  pio check -e ats125 --skip-packages \
    --fail-on-defect high --fail-on-defect medium 2>&1 | tail -6
  return ${PIPESTATUS[0]}
}

gate_format() {
  local cf
  cf=$(find_clang_format)
  if [ -z "$cf" ]; then
    echo "   clang-format $CLANG_FORMAT_VERSION not found."
    echo "   Versions format this tree differently, so only this one counts."
    echo "   python3 -m pip install --break-system-packages clang-format==$CLANG_FORMAT_VERSION"
    return 1
  fi
  local bad=0
  while IFS= read -r f; do
    if ! "$cf" --dry-run -Werror "$f" >/dev/null 2>&1; then
      echo "   not formatted: $f"
      bad=1
    fi
  done < <(find src test \( -name '*.c' -o -name '*.cpp' -o -name '*.h' \))
  [ "$bad" -eq 0 ] || echo "   run: $cf -i \$(find src test -name '*.c' -o -name '*.cpp' -o -name '*.h')"
  return $bad
}

# The fonts and lv_conf.h have to agree about packing, and the faces of
# letters past ASCII have to hold every character the language files use.
#
# lv_font_conv packs 4 bpp glyphs unless it is told not to, and LVGL only
# unpacks them when LV_USE_FONT_COMPRESSED is on. When the two disagree,
# lv_font_get_bitmap_fmt_txt returns NULL for every glyph and the panel draws
# its rectangles with no text in them. Nothing fails: the build is clean, the
# objects are created, the LVGL heap looks normal, and /api/state reports a
# healthy panel. LVGL does log a warning, which LV_USE_LOG 0 throws away.
#
# A character a face does not hold draws as nothing just as quietly, so the
# font tool works out each face's characters again from the language files
# and fails on any difference.
#
# Only a person looking at the radio would see either. It is a gate rather
# than a runtime check because it can be decided from the source.
gate_fonts() {
  local conf=src/ui/lv_conf.h
  local want bad=0
  want=$(grep -Eo '^#define LV_USE_FONT_COMPRESSED +[01]' "$conf" | grep -Eo '[01]$')
  if [ -z "$want" ]; then
    echo "   cannot find LV_USE_FONT_COMPRESSED in $conf"
    return 1
  fi
  while IFS= read -r f; do
    local fmt
    fmt=$(grep -Eo '\.bitmap_format = [0-9]+' "$f" | grep -Eo '[0-9]+$')
    if [ -z "$fmt" ]; then
      echo "   no bitmap_format in $f"
      bad=1
    elif [ "$fmt" != "0" ] && [ "$want" = "0" ]; then
      echo "   $f is packed and LV_USE_FONT_COMPRESSED is 0, so it draws nothing"
      bad=1
    elif [ "$fmt" != "0" ] && ! basename "$f" | grep -Eq '^font_(ext|zh)_'; then
      echo "   $f is packed, and a face drawn all the time is unpacked on every draw"
      bad=1
    fi
  done < <(find src/ui/fonts -name '*.c')
  [ "$bad" -eq 0 ] ||
    echo "   regenerate with tools/make_lvgl_font.py"
  python3 tools/make_lvgl_font.py --check || bad=1
  return $bad
}

# Whatever leaves the radio as data is English, whatever language the panel
# shows: the web page's script and the CSV import read some of those words
# back as values. txt() and the panel forms of the text helpers answer in the
# panel's language, so src/net/ calls none of them. It uses
# txtIn(TXT_ENGLISH, ...) and the helpers' English forms instead. A line just
# under a comment that says "A panel text" builds one on purpose, such as the
# date line under the frequency panel.
gate_english() {
  local hits
  hits=$(grep -nE -B1 '(^|[^A-Za-z0-9_])(txt|rdsPtyName|rdsPtyNameIn|rdsRtPlusLabel|tef668xErrorText|clockFormatDate)\(' src/net/*.cpp src/net/*.h |
    awk '/A panel text/ { skip = 1; next } /^--$/ { skip = 0; next } { if ($0 ~ /^[^ ]*:[0-9]+:/ && !skip) print; skip = 0 }')
  if [ -n "$hits" ]; then
    echo "$hits" | sed 's/^/   /'
    echo "   src/net/ sends English: use txtIn(TXT_ENGLISH, ...) or the helper's English form"
    return 1
  fi
  return 0
}

# The web page: built from web/ with Node, its browser tests run, and
# src/net/web_page.h checked to be what it builds to now, so a firmware never
# carries an old page.
gate_web() {
  if ! command -v npm >/dev/null 2>&1; then
    echo "   npm not found. Install Node $NODE_VERSION."
    return 1
  fi
  # The same Node as CI, and the packages the lock file names: a stale
  # node_modules builds the page with other versions, and the header it
  # checks then differs from the one CI builds.
  if [ "$(node --version 2>/dev/null)" != "v$NODE_VERSION" ]; then
    echo "   Node $(node --version 2>/dev/null) here; the page is built with $NODE_VERSION."
    return 1
  fi
  if ! node -e 'const a=require("./web/package-lock.json").packages,b=require("./web/node_modules/.package-lock.json").packages;for(const k in b)if(a[k]?.version!==b[k].version)process.exit(1)' 2>/dev/null; then
    npm --prefix web ci >/dev/null 2>&1 || {
      echo "   npm ci failed in web/"
      return 1
    }
  fi
  npm --prefix web run build >/dev/null 2>&1 || {
    echo "   the page did not build: npm --prefix web run build"
    return 1
  }
  CLANG_FORMAT=$(find_clang_format) python3 tools/web_page.py --check || return 1
  # The count when every test passes; each failure in full when one does not,
  # so the run itself says what broke.
  local out code
  out=$(mktemp)
  npm --prefix web test >"$out" 2>&1
  code=$?
  if [ "$code" -eq 0 ]; then
    tail -3 "$out"
  else
    grep -v '^\[' "$out" | tail -80
  fi
  rm -f "$out"
  return "$code"
}

gate_size() {
  # Flash is a number to watch, CI posts it on a pull request. Static RAM has a
  # limit: every byte of it is a byte less heap while the radio runs, and the
  # heap runs shortest during the update check.
  local log code used
  log=$(pio run -e ats125 2>&1)
  code=$?
  echo "$log" | grep -E 'RAM:|Flash:'
  if [ "$code" -ne 0 ]; then
    echo "$log" | tail -20
    return "$code"
  fi
  # A first build also rebuilds the framework, in a run of its own that prints
  # a line too. The last line is the image.
  used=$(echo "$log" | sed -n 's/^RAM:.*(used \([0-9]*\) bytes.*/\1/p' | tail -1)
  if [ -z "$used" ]; then
    echo "   static RAM could not be read from the build."
    return 1
  fi
  if [ "$used" -gt "$STATIC_RAM_LIMIT" ]; then
    echo "   static RAM is $used bytes, over the limit of $STATIC_RAM_LIMIT."
    return 1
  fi
}

[ "$#" -eq 0 ] && set -- all
for gate in "$@"; do
  case "$gate" in
    build)    run "build, ats125"        gate_build ;;
    test)     run "unit tests, native"   gate_test ;;
    coverage) run "coverage of the native build" gate_coverage ;;
    analysis) run "static analysis"      gate_analysis ;;
    format)   run "format"               gate_format ;;
    fonts)    run "fonts"                gate_fonts ;;
    english)  run "English for the web"  gate_english ;;
    web)      run "web page"             gate_web ;;
    size)     run "size"                 gate_size ;;
    all)
      run "build, ats125"      gate_build
      run "unit tests, native" gate_test
      run "coverage of the native build" gate_coverage
      run "static analysis"    gate_analysis
      run "format"             gate_format
      run "fonts"              gate_fonts
      run "English for the web" gate_english
      run "web page"           gate_web
      run "size"               gate_size
      ;;
    *)
      echo "unknown gate: $gate"
      echo "one of: build test coverage analysis format fonts english web size all"
      exit 2
      ;;
  esac
done

[ -n "$COVERAGE_DIR" ] && rm -rf "$COVERAGE_DIR"

printf '\n'
if [ "$failed" -eq 0 ]; then
  printf 'All gates passed.\n'
else
  printf 'Something failed. See above.\n'
fi
exit "$failed"
