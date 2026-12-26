# Radio Screen

The radio screen is the main screen. It shows the band, the station, the frequency, how the signal is, and four settings at the bottom. [Controls](Controls.md) says what each key does on it.

![The radio screen on FM 106.40 with the station MAGIC](https://raw.githubusercontent.com/zeevy/tef668x-esp32/master/assets/screens/fm.png)

The colours named on this page are those of the Nightwatch theme in the pictures. Other [themes](Display-and-Themes.md) use other colours in the same places.

From top to bottom:

1. **Header:** while Touch is On the menu symbol, then the band, and at the right the status marks and the clock.
2. **Frequency panel**, the large filled box: the station name, the frequency, the preset number, the modulation meter and the signal level.
3. **Text line:** the radio text, or the date.
4. **Tuning scale.**
5. **Four tiles:** tuning mode, squelch, filter width and volume. Each has a symbol before its value: two arrows, waves, an up and down arrow and a speaker.

## 1. Header

| Item | What it shows |
|---|---|
| Menu symbol | Four lines at the top left, only while **Controls > Touch** is On. A tap on it opens the menu, see [Touch Screen](Touch-Screen.md#the-radio-screen) |
| Band | `FM`, `OIRT`, `LW`, `MW` or `SW`. On shortwave inside a broadcast band, the metre band follows in grey, for example `31 m` |
| Wi-Fi mark | Always shown. On your network: green bars, 3 to 0 by the Wi-Fi signal. Joining: a search mark in grey. Serving the hotspot: a hotspot mark in amber. Wi-Fi off: a crossed mark in grey |
| PC mark | A laptop in green, left of the Wi-Fi mark, while a PC is connected over the [PC Link](PC-Tools.md) |
| Battery | Hidden on a new radio. Display > Battery set to `Percent` shows a filled shape, and `Volts` the same shape with the voltage after it. It turns to the theme's fault colour, red in Nightwatch, at 20 % or less |
| Sleep mark | A person in bed, only while Auto Off is on. It turns amber in the last 5 minutes |
| Lock mark | A lock in the same place, while the keys are locked. In the last 5 minutes before Auto Off the sleep mark shows there instead. See [Key lock](Controls.md#key-lock) |
| Clock | `HH:MM`, at the far right. It is hidden until the radio has the time from the network |

## 2. Frequency panel

| Item | What it shows |
|---|---|
| Name line | One of these, in this order: a short message for 1.5 seconds (such as `Logged 106.40`), the station's RDS name, the preset's name, on LW, MW and SW the station the [schedule](#station-names-on-lw-mw-and-sw) lists, or `---` |
| Frequency | FM and OIRT in MHz with two decimals, `106.40`. AM bands in kHz, `738` |
| Preset | `P12` above the unit, when the frequency is a stored preset |
| Unit | `MHz` or `kHz` |
| Modulation meter | 14 bars with a peak mark: how loud the broadcast is modulated, not the signal strength. Hidden while there is no reading |
| Level | The signal level in dBµV, as a whole number |

While you type a frequency, the digits show in place of the frequency, for example `104-`, and the preset number and unit are hidden.

## Station names on LW, MW and SW

AM stations send no name. The radio can show one from the [EiBi schedule](http://www.eibispace.de/), a list of who broadcasts on which frequency and when.

1. Download the current file from the EiBi site, such as `sked-b26.csv`. A new one comes out each season, in March and in October.
2. On the [web page](Web-Page.md#system), open System and choose the file under Station list.

The name line then shows the station listed for that frequency at this hour. `+2` after it means two more stations are listed at the same time, so what you hear may be one of those. Stations marked irregular in the list are shown every day. Lines the list gives for part of a season show only between their dates. It shows once the dial has rested for a moment, only when the radio has the time from the network, and only when the preset has no name of its own. Letters outside plain English show as `?`. Lines for special days, such as one Saturday a month, are left out.

## 3. Text line

On FM, the station's radio text, in blue, scrolling round. With no radio text, and on AM, it shows the date, for example `WEDNESDAY, 30th September 2026`. Before the radio has the time from the network, the line is empty. For the few seconds of an update check it says `CHECKING FOR UPDATES…` in amber instead (see [Updating](Updating.md#from-github-on-the-radio)), and while a station scan runs it says which band and how far, such as `Scanning SW 45/1000` (see [Station scan](Presets-and-Station-Scan.md#station-scan)). For the first 30 seconds with the radio's own hotspot up, it scrolls the hotspot's name and the address of the setup page, in amber, such as `Wi-Fi: tef668x-setup-A1B2   Open 192.168.4.1:8080` (see [First Start and Wi-Fi](First-Start-and-Wi-Fi.md)).

## 4. Tuning scale

The tuned frequency stays in the middle, under the pointer, and the scale moves past it. There is a mark every 100 kHz on FM and every 10 kHz on AM. Every tenth mark is long and has a number. The four marks on each side of the pointer rise with the signal: full height is 60 dBµV on FM and 45 dBµV on AM. Where the two ends of the band meet, the scale shows a dotted join, and only the end number nearer the middle, so the two numbers do not run together.

With Touch On, a tap on the scale opens the [band scope](Band-Scope.md), and a drag tunes.

## 5. Tiles

| Tile | Values | What it means |
|---|---|---|
| Tuning mode | `MAN`, `AUTO`, `MEM`, `MTR` | What a turn of the tuning knob does. See [Tuning](Tuning.md#tuning-modes) |
| Squelch, with waves | `OFF`, `AUTO`, or a level such as `15dB` | Squelch off, automatic, or Manual at that level, set with the volume knob |
| Filter width, with an up and down arrow | `AUTO`, or a width such as `84k` or `6k` | The filter width. `AUTO` means the tuner picks the width by itself, on FM and OIRT |
| Volume, with a speaker | `-6dB`, or `MUTE` | The volume. While muted the speaker gets a cross and it reads `MUTE`, both in red. The value turns grey while the squelch holds the sound back |

## Other bands and states

| Picture | What it shows |
|---|---|
| ![MW 738 kHz](https://raw.githubusercontent.com/zeevy/tef668x-esp32/master/assets/screens/mw.png) | Medium wave, 738 kHz. No RDS, so the name line is `---` and the text line is the date. Muted, so the volume tile shows a speaker with a cross and `MUTE`, in red. Low battery in red, Wi-Fi off |
| ![SW 9420 kHz](https://raw.githubusercontent.com/zeevy/tef668x-esp32/master/assets/screens/sw.png) | Shortwave, 9420 kHz in the `31 m` band, on preset P07 with the name `RADIO ROMANIA` |
| ![FM squelched](https://raw.githubusercontent.com/zeevy/tef668x-esp32/master/assets/screens/fm-squelched.png) | Manual squelch at 15 dB, a weak 12 dBµV signal, and the volume in grey because the squelch holds the sound back |
| ![FM logged](https://raw.githubusercontent.com/zeevy/tef668x-esp32/master/assets/screens/fm-logged.png) | `Logged 106.40` on the name line, just after a station log hold |
| ![FM typing](https://raw.githubusercontent.com/zeevy/tef668x-esp32/master/assets/screens/fm-typing.png) | `104-` being typed on the keypad |
| ![OIRT](https://raw.githubusercontent.com/zeevy/tef668x-esp32/master/assets/screens/oirt.png) | OIRT 70.30 MHz with RDS, and the hotspot mark in amber |

If the tuner fails at start up, the radio screen is replaced by a screen titled **Tuner** with the fault under it.
