#!/usr/bin/env bash
# Build everything (core, app, service, helper, shim, tests, and on Windows wheelbri-logi.dll; configures the build tree
# the first time; on Windows also the 32-bit shim, into build-x86, when MSYS2's 32-bit compiler is installed) and start
# the app (wheelbri.exe: a window with tabs and Start / Stop; the O key opens the logs folder). --test runs the whole
# unit test suite between the two, and starts nothing when a test fails; --test-failed runs only the tests that failed
# in the previous run (CTest's list in <build dir>/Testing/Temporary/LastTestsFailed.log), so a fix can be checked
# quickly; that list then holds only the ones still failing. A development build starts as Administrator
# (through PowerShell, which asks), so it does the privileged steps itself; --as-user starts it as you, as an installed
# WheelBri runs: then the WheelBri Helper must run (wheelbri-helper.exe --console from an Administrator shell, for this
# build folder).
#
# To start, the app needs the Target and the Mode (its other options may follow: wheelbri --help).
#
#   scripts/make/app.sh --target g25 --mode virtual                 build everything, start as Administrator
#   scripts/make/app.sh --test --target g25 --mode virtual          build everything, run all tests, then start
#   scripts/make/app.sh --test-failed --target g25 --mode virtual   ... run the last run's failed tests, then start
#   scripts/make/app.sh --as-user --target g25 --mode virtual       build and start as you (needs the helper)
#   scripts/make/app.sh --no-start                                  only build (with --test: build and test)
#   WE_BUILD_TYPE=Debug scripts/make/app.sh           a debug build

# shellcheck source=common.sh
source "$(dirname "$0")/common.sh"

start=1
as_user=0
tests=0
while [ $# -gt 0 ]; do
    case "$1" in
        --no-start) start=0; shift ;;
        --as-user) as_user=1; shift ;;
        --test) tests=1; shift ;;
        --test-failed) tests=2; shift ;;
        # A misspelled option of this script would otherwise go to the app, which does not start on it.
        --test*|--no-start*|--as-user*) fail "unknown option $1 (this script takes --test, --test-failed, --no-start, --as-user)" ;;
        *) break ;;
    esac
done

# Said before the build, not after it: the app does not start without them.
if [ $start -eq 1 ]; then
    case " $* " in *" --target "*) ;; *) fail "--target is missing (g25, g27, g920, g923, tm_rgt, tm_tmx), or --no-start to only build" ;; esac
    case " $* " in *" --mode "*) ;; *) fail "--mode is missing (virtual, shim), or --no-start to only build" ;; esac
fi

cmake_build
build_shim_x86
if [ $tests -eq 1 ]; then
    say "running all unit tests..."
    ctest --test-dir "$build_dir" --output-on-failure || fail "tests failed: the app is not started"
    ok "tests passed"
elif [ $tests -eq 2 ]; then
    failed_list="$build_dir/Testing/Temporary/LastTestsFailed.log"
    if [ -s "$failed_list" ]; then
        say "running the $(wc -l < "$failed_list") tests that failed last time..."
        ctest --test-dir "$build_dir" --rerun-failed --output-on-failure \
            || fail "tests still fail: the app is not started"
        ok "the tests that failed last time pass now (--test runs the whole suite)"
    else
        warn "no failed tests from the last run (or no run yet): no tests run (--test runs the whole suite)"
    fi
fi
if on_windows; then
    app="$build_dir/service/wheelbri.exe"
else
    app="$build_dir/service/wheelbri"
fi
ok "built: $app"
[ $start -eq 1 ] || exit 0

if on_windows; then
    app_args=""
    if [ $# -gt 0 ]; then
        # Paths after --config become Windows paths; everything is passed as one argument string.
        for arg in "$@"; do
            [ -e "$arg" ] && arg=$(cygpath -w "$(cd "$(dirname "$arg")" && pwd)/$(basename "$arg")")
            app_args+="\"$arg\" "
        done
    fi
    verb="-Verb RunAs"
    if [ $as_user -eq 1 ]; then
        verb=""
        say "starting $app ${app_args}as you (the WheelBri Helper must be running)"
    else
        say "starting $app ${app_args}(answer the Administrator prompt)"
    fi
    if [ -n "$app_args" ]; then
        powershell.exe -NoProfile -Command "Start-Process $verb -FilePath $(ps_quote "$(cygpath -w "$root/$app")") -ArgumentList $(ps_quote "${app_args% }")" \
            || fail "the app did not start (Administrator refused?)"
    else
        powershell.exe -NoProfile -Command "Start-Process $verb -FilePath $(ps_quote "$(cygpath -w "$root/$app")")" \
            || fail "the app did not start (Administrator refused?)"
    fi
else
    "$app" "$@"
fi
