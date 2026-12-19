#!/bin/sh
# Fails if the repository tracks anything of the game: native libraries, app packages, symbol indexes, data tables or
# recordings, or any file over 1 MiB. Runs in CI and before every push.
cd "$(dirname "$0")/.." || exit 1
status=0
bad=$(git ls-files | grep -Ei '\.(so(\.[0-9]+)*|dll|apk|apks|xapk|obb|bytes|rec)$|(^|/)names\.tsv$|\.csv$')
if [ -n "$bad" ]; then
  echo "files of the game, never committed:"
  echo "$bad"
  status=1
fi
big=$(git ls-files -z | xargs -0 -I{} sh -c 'test -f "{}" && [ $(wc -c < "{}") -gt 1048576 ] && echo "{}"')
if [ -n "$big" ]; then
  echo "files over 1 MiB:"
  echo "$big"
  status=1
fi
[ $status -eq 0 ] && echo "repository check: clean"
exit $status
