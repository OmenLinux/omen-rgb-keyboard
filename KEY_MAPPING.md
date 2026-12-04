# Omen Key Mapping

The driver intercepts the Omen key press and maps it to `KEY_MSDOS`, allowing you to bind custom shortcuts to it.

Fn-F12 (the Windows key lock, the padlock next to the Windows logo) is reported separately as `KEY_PROG1` (`XF86Launch1`). The two keys arrive as different WMI events, but both used to end up as `KEY_MSDOS`, so a shortcut bound to the Omen key also fired on Fn-F12. The keymap now is:

| Key | WMI event | Scancode | Reports |
|-----|-----------|----------|---------|
| Omen | `0x1d` | `0x21a5` | `KEY_MSDOS` |
| Fn-F12 lock on | `0x4` | `0x21a4` | `KEY_PROG1` |
| Fn-F12 lock off | `0x4` | `0x121a4` | `KEY_PROG1` |

The firmware locks the Windows key itself; the driver only exposes the event. An empty payload is resolved through the firmware hotkey query, so the Omen key on models that send it with no payload (OMEN 15-dh0xxx) still reports `KEY_MSDOS`.

### Setting Up Shortcuts

**GNOME:**
1. Open Settings → Keyboard → Keyboard Shortcuts
2. Click "+" to add a custom shortcut
3. Press the Omen key when prompted
4. Assign your desired action

**KDE Plasma:**
1. System Settings → Shortcuts → Custom Shortcuts
2. Edit → New → Global Shortcut → Command/URL
3. Set the trigger to the Omen key
4. Assign your command

**i3/Sway:**
Add to your config file:
```
bindsym XF86DOS exec your-command-here
```

### Customizing the Key Mapping

If you want to map the Omen key to a different key, edit `src/wmi/omen_wmi.c`:

```c
static const struct key_entry hp_wmi_keymap[] = {
    { KE_KEY, OMEN_KEY_SCANCODE, { KEY_MSDOS } },  // Change KEY_MSDOS to your preferred key
    { KE_END, 0 }
};
```

After changing, rebuild with `sudo make install`.

## Fn-F4 Backlight Key

On these models `Fn-F4` is handled entirely by the EC firmware: the lighting is switched on and off before the OS sees anything, and the press is not forwarded as a key event. That is why the key works on the lock screen and inside a session without any keymap, and why no hwdb entry or input handler is shipped for it.
