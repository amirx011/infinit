# Formula-recognition weights

This directory is a staging area, not a source directory.  Flutter requires the
asset entry to exist, so the README is committed; the 31 MB of INT8 ONNX that
the recognizer actually loads are fetched and copied here by
`scripts/common/stage_scanner_model.sh` when `INFINIT_RECOGNIZER=1`.

The weights are never committed.  A build without them has no scanner: there
is no classical fallback.
