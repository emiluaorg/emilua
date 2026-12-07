# DO NOT CALL THIS SCRIPT DIRECTLY.
# Run `meson test` on the build dir.

AWKSCRIPT="$1"
TEST="$2"

IFS= read -r HEADER < "$TEST.out" || {
    printf 'Missing test header in %s.out\n' "$TEST" >&2
    exit 1
}
case "$HEADER" in
    "# exit-code: "*)
        EXPECTED_EXIT_CODE="${HEADER#\# exit-code: }"
        ;;
    *)
        printf 'Invalid test header in %s.out\n' "$TEST" >&2
        exit 1
        ;;
esac
case "$EXPECTED_EXIT_CODE" in
    ''|*[!0-9]*)
        printf 'Invalid exit code in %s.out\n' "$TEST" >&2
        exit 1
        ;;
esac

OUTPUT=$(
    set -o pipefail
    # Preserve trailing newlines stripped by command substitution.
    "$EMILUA_BIN" "$TEST.lua" 2>&1 | base64
)
ACTUAL_EXIT_CODE=$?

printf '%s' "$OUTPUT" | base64 --decode | \
    "$AWK_BIN" -v TEST="$TEST" -f "$ERRNO_SED" -f "$AWKSCRIPT"
AWK_STATUS=$?

if [ "$ACTUAL_EXIT_CODE" -ne "$EXPECTED_EXIT_CODE" ]; then
    printf 'Expected exit status %s, got %s\n' \
        "$EXPECTED_EXIT_CODE" "$ACTUAL_EXIT_CODE" >&2
    exit 1
fi
exit "$AWK_STATUS"
