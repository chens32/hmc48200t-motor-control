# Public snapshot validation — 2026-12-02

The public development snapshot was checked locally before the initial push:

| Check | Result |
| --- | --- |
| `python -m unittest discover -s tools/tests` | 30 tests passed |
| `python tools/validate_repo.py` | Passed |
| `python tools/verify_pre_silicon_platform.py` | Passed |
| CMake portable host build, Debug | Passed with MSVC 19.51 |
| CTest portable host executables | 2/2 passed |
| Import-time source credential-pattern scan | No matches in 174 imported text files |

The final pre-push scan also includes newly authored maintenance files; its local audit is retained outside the published tree. Pattern scanning reduces accidental disclosure risk but is not a guarantee that every type of sensitive information is detectable.

`docs/source-snapshot.json` records raw import-byte SHA256 values. Git stores text with LF line endings according to `.gitattributes`; differences consisting only of CRLF normalization are not firmware logic changes. Maintenance changes intentionally replace the README, CODEOWNERS, and CI workflow; their preimages are retained locally outside the public repository.

There was no TI target rebuild, target connection, flashing, fault clear, ARM, PWM enable, motor run, power-stage test, or hardware qualification in this publication. The alpha.31 port fragments are not part of the host build. Remote GitHub Actions results must be checked separately from these local results.
