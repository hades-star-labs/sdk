# Compatibility

Each game build (the Android bundle's build number), the SDK versions checked against it, and the result of
`hslabs-selfcheck` on it. The same table is in `compatibility.json`. Nothing else of the game is recorded here.

| Game build | SDK | selfcheck |
|---|---|---|
| 66253 (6.625) | `main`, before the first release | every check passed |

The server makes clients update, so only the current build logs in. On a game update: make the index (`make index`),
run `make selfcheck`; if it passes, add the row; if not, the bindings are fixed and released, then the row is added.
