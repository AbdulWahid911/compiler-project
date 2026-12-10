#!/usr/bin/env bash
set -u
PASS=0
FAIL=0
EXE="../citu.exe"
if [[ ! -x "$EXE" && ! -f "$EXE" ]]; then
  EXE="../citu"
fi
if [[ ! -f "$EXE" ]]; then
  echo "citu executable not found. Build from repo root first."
  exit 1
fi

echo "=== VALID tests (expect exit 0) ==="
for f in valid/*.citu; do
  if "$EXE" "$f" >/dev/null 2>&1; then
    echo "PASS  $f"; PASS=$((PASS+1))
  else
    echo "FAIL  $f (expected 0)"; FAIL=$((FAIL+1))
  fi
done

echo
echo "=== INVALID tests (expect exit 1) ==="
for f in invalid/*.citu; do
  "$EXE" "$f" >/dev/null 2>&1
  ec=$?
  if [[ $ec -eq 1 ]]; then
    echo "PASS  $f"; PASS=$((PASS+1))
  else
    echo "FAIL  $f (expected 1, got $ec)"; FAIL=$((FAIL+1))
  fi
done

echo
echo "Results: $PASS passed, $FAIL failed"
[[ $FAIL -eq 0 ]]
