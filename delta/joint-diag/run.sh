#!/bin/ksh
# R11 update job for the owner's existing joint diagnostics application.
# No menu startup changes, no new boot loader and no phone or network operations.
set -f
umask 077
SD=$1
case "$SD" in /mnt/sdcard10t12|/mnt/sdcard20t12|/mnt/sdcard10t11|/mnt/sdcard20t11) ;; *) exit 64 ;; esac
KSH=/bin/ksh
# END JOB PLATFORM
ROOT="$SD/joint-diag"
TRACE="$SD/R22TRACE.TXT"
[ ! -L "$TRACE" ] || exit 73
mark() {
  (echo "rx22_start=2 stage=$1 attempt=${n:-na}" >> "$TRACE") 2>/dev/null || :
}
stop_log() { mark "$1"; exit 73; }
mark entered
[ -d "$ROOT" ] && [ ! -L "$ROOT" ] || { mark bad_root; exit 65; }
# Retry only before invoking the updater. Never repeat a vehicle update.
make_dir() {
  tries=0
  while [ "$tries" -lt 3 ]; do
    [ ! -e "$1" ] && [ ! -L "$1" ] || return 1
    mkdir "$1" && return 0
    tries=$((tries+1))
    if [ "$tries" -lt 3 ]; then mark mkdir_retry; sleep 1; fi
  done
  return 1
}
BASE="$ROOT/logs"
[ ! -L "$BASE" ] || stop_log unsafe_logs
if [ ! -d "$BASE" ]; then make_dir "$BASE" || stop_log logs_failed; fi
n=0
while [ -d "$BASE/r11-$n" ] || [ -d "$ROOT/r18-$n" ]; do
  n=$((n+1))
  [ "$n" -le 999 ] || stop_log log_limit
done
mark allocating
DIR="$BASE/r11-$n"
if ! make_dir "$DIR"; then
  [ ! -e "$DIR" ] && [ ! -L "$DIR" ] || stop_log log_collision
  mark alternate_log
  DIR="$ROOT/r18-$n"
  make_dir "$DIR" || stop_log mkdir_failed
fi
STATUS="$DIR/update.txt"
tries=0
while ! (echo "phase=begin release=r11-pair-rx22 installer=pair-rx22-d1 attempt=$n" > "$STATUS") 2>/dev/null; do
  tries=$((tries+1))
  [ "$tries" -lt 3 ] || stop_log status_failed
  mark status_retry
  sleep 1
done
[ ! -L "$SD/R11-RESULT.txt" ] || stop_log unsafe_result
tries=0
while ! (echo "r11_begin=$n" >> "$SD/R11-RESULT.txt") 2>/dev/null; do
  tries=$((tries+1))
  [ "$tries" -lt 3 ] || stop_log receipt_failed
  mark receipt_retry
  sleep 1
done
mark logged
finish_job() {
  mark "$2"
  echo "phase=finished release=r11-pair-rx22 exit=$1 result=$2" >> "$STATUS" || exit 73
  echo "attempt=$n result=$2 exit=$1 build=pair-rx22" >> "$SD/R11-RESULT.txt" || exit 73
  HELPER="$ROOT/carplay-phone-first-20261119/config-sync"
  if [ -f "$HELPER" ] && [ ! -L "$HELPER" ]; then
    C=$(cksum "$HELPER") && (
      set -- $C
      [ "$1:$2" = 2508607911:7805 ] && "$HELPER" --sync
    ) >/dev/null 2>&1
  fi
  exit "$1"
}
[ -f "$SD/R11.sh" ] && [ ! -L "$SD/R11.sh" ] || finish_job 69 missing_update
checksum=$(cksum "$SD/R11.sh") || finish_job 69 update_unreadable
set -- $checksum
[ "$1:$2" = "2625913727:12375" ] || finish_job 69 update_changed
mark installing
"$KSH" "$SD/R11.sh" install >> "$STATUS" 2>&1
rc=$?
if [ "$rc" != 0 ]; then finish_job "$rc" install_stopped; fi
if grep '^r11_install=receiver_updated ' "$STATUS" >/dev/null; then
    finish_job 0 receiver_updated
fi
if grep '^r11_install=already_current$' "$STATUS" >/dev/null; then
    # On subsequent insertions keep the card's existing log-export behavior.
    (
    set +f
case "$SD" in /mnt/sdcard10t11|/mnt/sdcard10t12|/mnt/sdcard20t11|/mnt/sdcard20t12) ;; *) exit 64 ;; esac
[ "$(uname -s)" = QNX ] && [ "$(uname -m)" = HB_SH7785 ] || exit 65
[ "$(cat /dev/shmem/sw_trainname.txt)" = HN+_CN_AU3G_K0742 ] || exit 65
ROOT="$SD/joint-diag"
[ -d "$ROOT" ] && [ ! -L "$ROOT" ] || exit 65
N=0
while [ -e "$ROOT/carplay-log-export-$N" ] || [ -L "$ROOT/carplay-log-export-$N" ]; do
    N=$((N+1))
    [ "$N" -le 999 ] || exit 73
done
OUT="$ROOT/carplay-log-export-$N"
mkdir "$OUT" || exit 73
REPORT="$OUT/summary.txt"
echo 'log_export=begin read_only_vehicle=1' > "$REPORT" || exit 73
COUNT=0
COPIED=0
FAILED=0
CHANGED=0
for PARENT in /fs/tmpfs "$ROOT/logs"; do
    [ -d "$PARENT" ] && [ ! -L "$PARENT" ] || continue
    for SRC in "$PARENT"/carplay-live-*; do
        [ -d "$SRC" ] && [ ! -L "$SRC" ] || continue
        COUNT=$((COUNT+1))
        D="$OUT/session-$COUNT"
        mkdir "$D" || exit 73
        echo "session=$COUNT source=$SRC" >> "$REPORT"
        for NAME in status.txt phone-session.txt sync.txt; do
            F="$SRC/$NAME"
            [ -f "$F" ] && [ ! -L "$F" ] || continue
            if cp "$F" "$D/$NAME"; then
                COPIED=$((COPIED+1))
                A=$(cksum < "$F" 2>/dev/null)
                B=$(cksum < "$D/$NAME" 2>/dev/null)
                if [ -n "$A" ] && [ "$A" = "$B" ]; then
                    echo "session=$COUNT file=$NAME copied=verified" >> "$REPORT"
                else
                    CHANGED=$((CHANGED+1))
                    echo "session=$COUNT file=$NAME copied=source_changed_or_unverified" >> "$REPORT"
                fi
            else
                FAILED=$((FAILED+1))
                echo "session=$COUNT file=$NAME copied=failed" >> "$REPORT"
            fi
        done
    done
done
if [ "$COPIED" -eq 0 ]; then RESULT=no_logs_found
elif [ "$FAILED" -ne 0 ]; then RESULT=partial
else RESULT=complete
fi
echo "log_export=$RESULT sessions=$COUNT files=$COPIED failed=$FAILED changed=$CHANGED" >> "$REPORT"
HELPER="$ROOT/carplay-phone-first-20261119/config-sync"
if [ -f "$HELPER" ] && [ ! -L "$HELPER" ]; then
    set -- $(cksum "$HELPER")
    if [ "$1:$2" = 2508607911:7805 ]; then
        "$HELPER" --sync >> "$REPORT" 2>&1
    fi
fi
[ "$FAILED" -eq 0 ] || exit 74
exit 0

    ) >> "$STATUS" 2>&1
    export_rc=$?
    echo "r11_export_exit=$export_rc" >> "$STATUS"
    finish_job 0 already_current
fi
finish_job 75 no_install_receipt
