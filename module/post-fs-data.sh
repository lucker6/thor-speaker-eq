#!/system/bin/sh
# Mount libthoreq.so into the vendor soundfx directory and the extended
# audio_effects.xml before the audio HAL and audioserver start. Mounts are
# not persistent: removing or disabling the module undoes everything on reboot.
MODDIR=${0%/*}
SFX=/vendor/lib64/soundfx
XML=/vendor/etc/audio/sku_kalama/audio_effects.xml
STAGE=/dev/thoreq_soundfx
exec >"$MODDIR/thoreq.log" 2>&1
echo "post-fs-data $(date '+%F %T')"

if [ ! -f "$XML" ] || [ ! -d "$SFX" ] || [ ! -f "$MODDIR/libthoreq.so" ]; then
    echo "missing $XML, $SFX or libthoreq.so - nothing mounted"
    exit 0
fi
if [ -f "$SFX/libthoreq.so" ]; then
    echo "already mounted"
    exit 0
fi

mkdir -p "$STAGE" || exit 0
mount -t tmpfs -o mode=0755 tmpfs "$STAGE" || { echo "tmpfs failed"; exit 0; }
cp -a "$SFX/." "$STAGE/" || { umount "$STAGE"; echo "copy failed"; exit 0; }
cp "$MODDIR/libthoreq.so" "$STAGE/libthoreq.so"
chown -R 0:0 "$STAGE"
chmod 0755 "$STAGE"
chmod 0644 "$STAGE"/*
chcon -R u:object_r:vendor_file:s0 "$STAGE"
mount -o bind "$STAGE" "$SFX" || { umount "$STAGE"; echo "bind soundfx failed"; exit 0; }

chown 0:0 "$MODDIR/audio_effects.xml"
chmod 0644 "$MODDIR/audio_effects.xml"
chcon u:object_r:vendor_configs_file:s0 "$MODDIR/audio_effects.xml"
if ! mount -o bind "$MODDIR/audio_effects.xml" "$XML"; then
    echo "bind audio_effects.xml failed - undoing soundfx mount"
    umount "$SFX"
    umount "$STAGE"
    exit 0
fi
echo "mounted: $(ls -Z "$SFX/libthoreq.so")"
