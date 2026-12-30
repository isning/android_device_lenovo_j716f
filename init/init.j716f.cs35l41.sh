#!/vendor/bin/sh
# SPDX-License-Identifier: Apache-2.0
# Ensure QRTR node 1 is configured before ADSP APR/GPR binds sound card 0,
# preload Cirrus Logic CS35L41 Halo Protection DSP firmware asynchronously,
# wait for wm_adsp CAL_R controls, and program factory persist impedance calibration.

/vendor/bin/qrtr-cfg 1 >/dev/null 2>&1 || true

# Wait up to 6s for initial sound card 0 probe; if ADSP auto-booted prior to qrtr-cfg 1,
# cycle ADSP remoteproc once so q6afe/q6adm/snd-soc-sm8250 bind cleanly.
i=0
while [ "$i" -lt 12 ]; do
    [ -e /dev/snd/controlC0 ] && break
    sleep 0.5
    i=$((i + 1))
done

if [ ! -e /dev/snd/controlC0 ]; then
    for r in /sys/class/remoteproc/remoteproc*; do
        if [ "$(cat "$r/name" 2>/dev/null)" = "adsp" ]; then
            echo stop > "$r/state" 2>/dev/null || true
            sleep 1
            echo start > "$r/state" 2>/dev/null || true
            break
        fi
    done
    i=0
    while [ "$i" -lt 30 ]; do
        [ -e /dev/snd/controlC0 ] && break
        sleep 0.5
        i=$((i + 1))
    done
    if [ -e /dev/snd/controlC0 ]; then
        stop vendor.audio-hal-aidl 2>/dev/null || true
        start vendor.audio-hal-aidl 2>/dev/null || true
    fi
fi

[ -e /dev/snd/controlC0 ] || exit 0

PERSIST_DIR="/mnt/vendor/persist/audio"
TINYMIX=""
tinymix_set() {
    if [ "$TINYMIX_MODE" = "set" ]; then
        "$TINYMIX" -D 0 set "$@" >/dev/null 2>&1 || true
    else
        "$TINYMIX" -D 0 "$@" >/dev/null 2>&1 || true
    fi
}

if [ -x /vendor/bin/tinymix2 ]; then
    TINYMIX="/vendor/bin/tinymix2"; TINYMIX_MODE="set"
elif [ -x /vendor/bin/tinymix ]; then
    TINYMIX="/vendor/bin/tinymix"; TINYMIX_MODE="noset"
else
    exit 0
fi

# Phase 1: Disable DRE (required when PCM Source = DSP) and trigger Halo Protection preload
for pfx in "" "SPK2 " "SPK3 " "SPK4 "; do
    tinymix_set "${pfx}DRE Switch" 0
    tinymix_set "${pfx}DSP1 Firmware" "Protection"
    if ! "$TINYMIX" -D 0 "${pfx}DSP1 Protection cd CAL_R" >/dev/null 2>&1; then
        tinymix_set "${pfx}DSP1 Preload Switch" 0
        sleep 0.1
        tinymix_set "${pfx}DSP1 Preload Switch" 1
    fi
done

# Phase 2: Wait up to 12s for asynchronous wm_adsp I2C firmware download to expose CAL_R on all 4 amps
w=0
while [ "$w" -lt 24 ]; do
    if "$TINYMIX" -D 0 "DSP1 Protection cd CAL_R" >/dev/null 2>&1 && \
       "$TINYMIX" -D 0 "SPK2 DSP1 Protection cd CAL_R" >/dev/null 2>&1 && \
       "$TINYMIX" -D 0 "SPK3 DSP1 Protection cd CAL_R" >/dev/null 2>&1 && \
       "$TINYMIX" -D 0 "SPK4 DSP1 Protection cd CAL_R" >/dev/null 2>&1; then
        break
    fi
    sleep 0.5
    w=$((w + 1))
done

apply_spk() {
    idx="$1"
    pfx="$2"

    cal_r="9096"
    amb="28"
    if [ -r "${PERSIST_DIR}/spk_${idx}_cal_r" ]; then
        val="$(tr -dc '0-9' < "${PERSIST_DIR}/spk_${idx}_cal_r")"
        [ -n "$val" ] && cal_r="$val"
    fi
    if [ -r "${PERSIST_DIR}/spk_${idx}_ambient" ]; then
        val="$(tr -dc '0-9' < "${PERSIST_DIR}/spk_${idx}_ambient")"
        [ -n "$val" ] && amb="$val"
    fi
    status=1
    csum=$((cal_r + status))

    b0=$(( (cal_r >> 24) & 255 )); b1=$(( (cal_r >> 16) & 255 )); b2=$(( (cal_r >> 8) & 255 )); b3=$(( cal_r & 255 ))
    tinymix_set "${pfx}DSP1 Protection cd CAL_R" "$b0" "$b1" "$b2" "$b3"

    b0=$(( (amb >> 24) & 255 )); b1=$(( (amb >> 16) & 255 )); b2=$(( (amb >> 8) & 255 )); b3=$(( amb & 255 ))
    tinymix_set "${pfx}DSP1 Protection cd CAL_AMBIENT" "$b0" "$b1" "$b2" "$b3"

    tinymix_set "${pfx}DSP1 Protection cd CAL_STATUS" 0 0 0 1

    b0=$(( (csum >> 24) & 255 )); b1=$(( (csum >> 16) & 255 )); b2=$(( (csum >> 8) & 255 )); b3=$(( csum & 255 ))
    tinymix_set "${pfx}DSP1 Protection cd CAL_CHECKSUM" "$b0" "$b1" "$b2" "$b3"

    tinymix_set "${pfx}DSP1 Protection cd CAL_SET_STATUS" 0 0 0 1
}

apply_spk 1 ""
apply_spk 2 "SPK2 "
apply_spk 3 "SPK3 "
apply_spk 4 "SPK4 "
exit 0
