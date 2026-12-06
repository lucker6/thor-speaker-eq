# KernelSU module installer hook (sourced by ksud; $MODPATH is set).
if [ "$(getprop ro.product.device)" != "kalama" ]; then
    abort "! This module is only for the AYN Thor (kalama)."
fi
if [ ! -f /vendor/etc/audio/sku_kalama/audio_effects.xml ]; then
    abort "! /vendor/etc/audio/sku_kalama/audio_effects.xml not found."
fi
if [ -f /vendor/lib64/soundfx/libjamesdsp.so ]; then
    ui_print "! JamesDSP is mounted (e.g. by ThorTune). Turn that off first,"
    ui_print "! otherwise it replaces this module's files after boot."
fi
set_perm_recursive "$MODPATH" 0 0 0755 0644
set_perm "$MODPATH/post-fs-data.sh" 0 0 0755
set_perm "$MODPATH/action.sh" 0 0 0755
set_perm "$MODPATH/uninstall.sh" 0 0 0755
ui_print "- Reboot to activate. Toggle with the action button or the quick settings tile."
