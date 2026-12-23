#!/usr/bin/env bash
# Print the changelog.md section for version X.Y.Z. The heading may be vX.Y.Z,
# or vX.Y when Z is 0. Fails if the section is missing or empty.
set -euo pipefail
version="$1"
notes="$(awk -v full="v${version}" -v short="v${version%.0}" '
    { sub(/\r$/, "") }
    /^v[0-9]+(\.[0-9]+)+$/ { on = ($0 == full || $0 == short); next }
    on && NF { print }
' "$(dirname "$0")/../changelog.md")"
[[ -n "${notes}" ]] || { echo "::error::changelog.md has no section for v${version}" >&2; exit 1; }
printf '%s\n' "${notes}"
