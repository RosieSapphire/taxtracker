#!/bin/bash
set -euo pipefail

###############################################################
# TODO: Add a mode to list all the TODOs and FIXMEs and shit. #
###############################################################

#################
# CONFIGURATION #
#################

CC=clang-20
PROG_EXE="taxtrack"
PROG_ARGS=()
SRC=("main.c")
OBJ=("main.o")

WARN_YES=(
        -Wall
        -Wextra
        -Weverything
        -Werror
        -Wpedantic
)

WARN_NO=(
        -Wno-unsafe-buffer-usage
        -Wno-switch-enum
)

WARNFLAGS=(
        "${WARN_YES[@]}"
        "${WARN_NO[@]}"
)

CSTD=(-std=c99)

CFLAGS=(
        "${WARNFLAGS[@]}"
        "${CSTD[@]}"
)

LDFLAGS=()
LDLIBS=()

##################
# INITIALIZATION #
##################

VERBOSE=false
DEBUG=false
CLEAR=false
SHOW_HELP=false
DEBUG_INTERNAL=false
ASAN=false
RUN=true

#############
# UTILITIES #
#############

SCRIPT_NAME=${0##*/}

print_usage()
{
        cat << EOF
Usage: $SCRIPT_NAME [OPTIONS] [-- PROGRAM_ARGS...]

Build and optionally run $PROG_EXE

Options:
  -v, --verbose         Verbose output.
  -d, --debug           Build with debug flags.
  -A, --asan            Enable Address Sanitizer
  -c, --clean           Clean previous output before building.
      --cc CC           Specify C compiler. Default: $CC.
      --no-run          Build only; do not execute program.
  -h, --help            Show this help message.
  -I, --internal        Debug internal script info.

Examples:
  $SCRIPT_NAME
  $SCRIPT_NAME -d -v
  $SCRIPT_NAME --debug --verbose
  $SCRIPT_NAME -c --no-run
  $SCRIPT_NAME --clean --no-run --cc=tinyc --debug
EOF
}

die()
{
        printf "%s: error: %s\n" "$SCRIPT_NAME" "$*" >&2
        exit 1
}

log()
{
        printf "%s\n" "$*"
}

cmd_run()
{
        if "$VERBOSE"; then
                printf "+"
                printf " %q" "$@"
                printf "\n"
        fi

        "$@"
}

clean()
{
        cmd_run rm -f -- "$PROG_EXE" "${OBJ[@]}"
}

build()
{
        local i

        for i in "${!SRC[@]}"; do
                log "    [CC] ${SRC[$i]}"
                cmd_run "$CC" "${CFLAGS[@]}" -o "${OBJ[$i]}" -c "${SRC[$i]}"
        done

        log "    [LD] $PROG_EXE"
        cmd_run "$CC" "${CFLAGS[@]}" "${LDFLAGS[@]}" -o \
                "$PROG_EXE" "${OBJ[@]}" "${LDLIBS[@]}"
}

##################
# FLAGS TO STATE #
##################

while (($# > 0)); do
        case $1 in
                -v|--verbose)
                        VERBOSE=true
                        shift
                        ;;

                -d|--debug)
                        DEBUG=true
                        shift
                        ;;

                -A|--asan)
                        ASAN=true
                        shift
                        ;;

                -c|--clean)
                        CLEAR=true
                        shift
                        ;;

                --cc)
                        shift
                        (($# > 0)) || die "--cc requires an argument."
                        CC=$1
                        shift
                        ;;

                --cc=*)
                        CC=${1#*=}
                        shift
                        ;;

                --no-run)
                        RUN=false
                        shift
                        ;;

                -h|--help)
                        SHOW_HELP=true
                        shift
                        ;;

                -I|--internal)
                        DEBUG_INTERNAL=true
                        shift
                        ;;

                --)
                        shift
                        PROG_ARGS=("$@")

                        if [[ -z "${PROG_ARGS[@]}" ]]; then
                                die "passing -- with no arguments."
                        fi

                        break
                        ;;

                -*)
                        die "unknown option: $1"
                        ;;

                *)
                        die "unknown input: $1"
                        ;;
        esac
done

#################
# PROCESS STATE #
#################

# If showing help, do that first and immediately exit.
if "$SHOW_HELP"; then
        print_usage
        exit 0
fi

if "$DEBUG"; then
        CFLAGS+=(
                -Og
                -ggdb3
                -DDEBUG
        )
else
        CFLAGS+=(
                -O3
                -DNDEBUG
        )
fi

if "$DEBUG_INTERNAL"; then
        cat << EOF
[Internal Script Info]
    Compiler {
        Executable=$CC
        Flags=$CFLAGS
    }

    State {
        VERBOSE=$VERBOSE
        DEBUG=$DEBUG
        CLEAR=$CLEAR
        SHOW_HELP=$SHOW_HELP
        DEBUG_INTERNAL=$DEBUG_INTERNAL
        ASAN=$ASAN
        RUN=$RUN
    }
EOF
fi

if "$CLEAR"; then
        log "Cleaning previous build."
        cmd_run clean
fi

#################
# BUILD AND RUN #
#################

build

if "$RUN"; then
        log "Running \"$PROG_EXE\"."
        cmd_run "./$PROG_EXE" "${PROG_ARGS[@]}"
fi
