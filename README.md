# yasumi

A sleep daemon for Wayland display servers supporting wlr-output-management. By default, once only eDP-1 is connected but disabled by lid-switch logic, the user-specified command will be run after 5 seconds.

The name of the display, the debounce timeout and the sleep command are all configurable.

## How to use

### Build and install

```sh
meson setup build
ninja -C build
sudo ninja -C build install
```

### Run

Have the following run once your display server has started:

```sh
yasumi -s "systemctl sleep"
```

This can for example be an `exec` command in your sway config.

If you want yasumi to also be responsible for locking the screen, the sleep command should be prefixed by a command that locks before sleeping. - e.g., `-s "swaylock -f; systemctl sleep"`.

## How to discuss

Go to #kennylevinsen @ irc.libera.chat to discuss, or use ~kennylevinsen/public-inbox@lists.sr.ht.
