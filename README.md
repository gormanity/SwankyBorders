# <img src="images/swankyborders.png" width="56" height="56" align="absmiddle" alt=""> SwankyBorders

<img align="right" width="50%" src="images/screenshot.png" alt="Screenshot">

SwankyBorders highlights the focused window on macOS 14 and later. It is a
fork of [JankyBorders](https://github.com/FelixKratz/JankyBorders) by Felix Kratz.

On macOS 27, borders hide as Mission Control opens and return when you
leave the overview or cancel a swipe. The executable is still called
`borders` and reads your existing `~/.config/borders/bordersrc`.

## Usage

### Install with Homebrew

```bash
brew install gormanity/tap/swankyborders
```

If you're switching from JankyBorders, stop it first and run `brew unlink borders`
before installing SwankyBorders. Both packages provide the `borders` command.

Keep your existing window manager or login launcher if it already starts
`borders`. Otherwise, start SwankyBorders now and at login with:

```bash
brew services start swankyborders
```

### Install with mise

For releases with a signed Packslip manifest, choose this instead of Homebrew:

```bash
mise use -g packslip:github.com/gormanity/SwankyBorders@latest
borders --version
```

Use the installed executable path from `mise which borders` in your window
manager or login launcher. Start only one copy of `borders`.

### Build from source

With the Xcode Command Line Tools installed, run these commands from the
repository root:

```bash
make
./bin/borders --version
```

Stop any running instance of `borders` before starting `./bin/borders`.
Both projects use the same control channel, so a second instance can send
options to the first one instead of starting SwankyBorders.

For the startup examples below, use the absolute path to this build or put
its `bin` directory first on your startup environment's `PATH`.

### Bootstrap with yabai
For example, if you are using `yabai`, you could add:
```bash
borders active_color=0xffe1e3e4 inactive_color=0xff494d64 width=5.0 &
```
to the very end of your `yabairc`. This will start the borders with the
specified options along with yabai.

### Bootstrap with AeroSpace
You could add:
```toml
after-startup-command = [
  'exec-and-forget borders active_color=0xffe1e3e4 inactive_color=0xff494d64 width=5.0'
]
```
to your `aerospace.toml`. This will start borders with the specified options
along with AeroSpace.

### Configuring the appearance
You can either configure the appearance directly when starting the borders
process (as shown in "Bootstrap with yabai") or use a configuration file.
The appearance can be adapted at any point in time.

#### Using a configuration file (Optional)
If the primary `borders` process is started without any arguments,
it will search for a file at
`~/.config/borders/bordersrc` and execute it on launch if found.

An example configuration file could look like this:
`~/.config/borders/bordersrc`
```bash
#!/bin/bash

options=(
	style=round
	width=6.0
	hidpi=off
	active_color=0xffe2e2e3
	inactive_color=0xff414550
)

borders "${options[@]}"
```

#### Updating the border properties during runtime
If a `borders` process is already running, invoking a new `borders` instance
with any combination of the available options will update the properties of
the already running instance.

## Documentation

Read the [manual](docs/borders.1.scd) or run `man ./docs/borders.1` from the
repository root.
