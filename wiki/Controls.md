# Controls

Every button, knob and key, on every screen. The buttons, the knob press and ENTER can be tapped or held. A hold is 600 ms: it acts while the key is still down. A tap acts when you let go. The digits and DX act as soon as they go down, and have no hold.

<!-- photo: the front of the ATS-125 with numbered callouts on the tuning knob, the volume knob, BAND, BW, MODE, the keypad, ENTER and DX -->

## The controls

| Control | Where |
|---|---|
| Tuning knob | Turns, and presses down. The push is called PUSH in the HTTP API |
| Volume knob | Turns only |
| BAND, BW, MODE | Three buttons |
| Keypad | Digits 0 to 9, ENTER and DX |

When the tuning knob tunes, turning it fast moves it further: two, four or six steps for each click. In MEM mode, the menu, the RDS pages, the bandwidth page and the cursors of the DX Scope and Catches pages, one click is always one step. If you turn the knob while you press it, the press is dropped.

## On the radio screen

![What each key opens from the radio screen](images/keys.svg)

| Control | Tap or turn | Hold |
|---|---|---|
| Tuning knob, turn | Tunes, by the tuning mode: **MAN** steps by the step size, **AUTO** seeks the next station, **MEM** goes to the next preset, **MTR** (shortwave only) seeks the next station inside the broadcast metre bands | |
| Tuning knob, press | Opens the menu | Writes the station to the [station log](Station-Log.md) |
| BAND | The next band: LW, MW, SW, OIRT, FM, then LW again | The RDS pages, on FM and OIRT. On AM it shows `Switch to FM first` |
| BW | The next filter width. On FM the list includes automatic | The bandwidth page |
| MODE | The next tuning mode: MAN, AUTO, MEM, and MTR on shortwave | The menu |
| 0 to 9 | Types a frequency | |
| ENTER | Tunes the typed frequency | Writes the station to the station log |
| DX | Opens DX mode, on FM and OIRT. On LW, MW and SW it opens the band scope | |
| Volume knob | The volume. In Manual squelch, the squelch level | |

In AUTO and MTR, a turn starts a seek. Turning the same way again stops it, and turning the other way seeks the other way.

After a station log hold, the name line above the frequency says what happened for 1.5 seconds: `Logged` and the frequency, `Already logged`, `Not logged`, `Scan running - wait` or `Still tuning - wait`.

## Typing a frequency

Type the digits on the keypad, then press ENTER. [Tuning](Tuning.md#typing-a-frequency) has the details. You do not type a decimal point: the radio reads the number in the unit of the band, and tries the band you are on first. For example, `1064` on FM tunes 106.4 MHz, and `909` on MW tunes 909 kHz.

- If the number does not fit the band you are on, and fits more than one other band, a list asks which band to tune.
- If it fits no band, the screen says that the number `is in no band`.
- Up to 7 digits are taken. The number is dropped after **Controls > Keypad Timeout** with no key, 20 seconds on a new radio.
- A turn of the knob, the knob press, BAND, BW, MODE, DX or a touch on the screen drops the number and does nothing else. On the [frequency keypad](Touch-Screen.md#the-frequency-keypad) the keys do what that page says instead.

## In the menu

The menu has three levels: the groups, the rows of a group, and some rows that open a sub-group.

| Control | Tap or turn | Hold |
|---|---|---|
| Tuning knob, turn | Moves one row. While a value is being changed, changes the value | |
| Tuning knob, press | Opens a group or sub-group, starts changing a value, or runs an action. While a value is being changed, saves it | Goes back one level. While a value is being changed, puts it back as it was |
| ENTER | The same as the knob press | The same as the knob hold |
| MODE | The same as the knob hold | Closes the menu, putting back a value being changed |
| BAND, BW | Nothing | Nothing |
| Keypad | Nothing, except the digits of the Web PIN | |

Most values change as you turn, so you hear or see the result at once. A few act only when you press to save them: the themes, Display Rotation, Wi-Fi, Hotspot, IP Address, Web Server, PC Link and Web PIN. If you go back without saving a value, the old value comes back, and a bar row whose value you moved shows `Not saved`. With no input for 60 seconds, the menu closes and the radio screen comes back. **Controls > Menu Timeout** sets another time, 10 s to 120 s. If a value was changed and not saved when the menu closed, the name line says so for 1.5 seconds, for example `Brightness not saved`.

**About > Keys** lists what each key does, on the radio itself.

A press on **Presets** or **Station Log** while the list is empty opens nothing, and the row says `No presets yet` or `Nothing logged yet`.

The menu opens again on the row you left, until the radio restarts.

## On the RDS pages

Hold BAND on FM or OIRT to open them. They always open on the first page, and they do not time out. See [RDS](RDS.md) for what each page shows.

| Control | Tap or turn | Hold |
|---|---|---|
| Tuning knob, turn | The next or previous page. While picking on page 3, moves the ring | |
| Tuning knob, press | On page 3, starts picking a frequency, then tunes to it. Nothing on the other pages | Stops picking, else closes the RDS pages |
| BAND | Nothing | Closes the RDS pages |
| BW | The next filter width. Over DX mode, DX mode's width, and only when the DX page is under the RDS pages | The bandwidth page |
| MODE | Closes the RDS pages | The menu |
| ENTER | The next page. While picking, tunes | Writes the station to the station log |
| DX | Opens DX mode. When the RDS pages were opened over DX mode, it closes both and goes back to the radio screen | |

## In DX mode

Press DX on FM or OIRT to open it. See [DX Mode](DX-Mode.md). It has four pages, **DX**, **Scope**, **Scanner** and **Catches**, and opens on DX. It does not time out, and it closes if the radio goes to an AM band.

These work on every page:

| Control | Tap | Hold |
|---|---|---|
| BAND | The next page | The RDS pages, over DX mode |
| BW | On the DX page, the next filter width for DX mode. On the Scope page, the next sweep to compare with | The bandwidth page |
| MODE | Leaves DX mode | The menu |
| ENTER | The next page | Writes the station to the station log |
| DX | Leaves DX mode | |

The tuning knob does something different on each page:

| Page | Turn | Press | Hold |
|---|---|---|---|
| DX | Tunes by the step size | The RDS pages, over DX mode | Leaves DX mode |
| Scope | Moves the cursor one channel | Starts or stops a sweep | Tunes to the cursor |
| Scanner | Tunes, only while the scanner is stopped | Starts the scan, or goes on with it | Leaves DX mode |
| Catches | Moves the cursor one row | Tunes to that catch | Writes that catch to the station log. With no catches, leaves DX mode |

While the scanner runs, any key or turn only stops it, and so does a touch while the screen is lit.

## On the band scope

Open it from Go To in the menu, with a tap on the scale, or with DX on LW, MW or SW. See [Band Scope](Band-Scope.md).

| Control | Tap or turn | Hold |
|---|---|---|
| Tuning knob, turn | Moves the cursor one channel | |
| Tuning knob, press | Sweeps again, or stops the sweep that is running | Tunes to the cursor's channel |
| ENTER | The same as the knob press | The same as the knob hold |
| BAND | The whole band or the span round the dial, and sweeps again. On SW the whole band is the metre band; between two metre bands, the span again | Nothing |
| MODE | Closes the band scope | The menu |
| DX | Closes the band scope | |
| BW, digits | Nothing | |

## On the bandwidth page

Hold BW to open it. It shows a tile for each filter width of the band, and on FM also **iMS** and **EQ**. See [Sound and Bandwidth](Sound-and-Bandwidth.md).

| Control | Tap or turn | Hold |
|---|---|---|
| Tuning knob, turn | Moves between the tiles | |
| Tuning knob, press | Picks that width, or turns iMS or EQ on or off. On **Close**, closes the page | Closes the page |
| ENTER | The same as the knob press | Nothing |
| BW | Closes the page | |
| MODE | Closes the page | The menu |
| BAND, keypad | Nothing | |

With no input for 60 seconds, or the Menu Timeout time, the page closes. It also closes if the band changes.

## Key lock

Lock the keys when you carry the radio, so a bag cannot press them. Pick **Go To > Lock Keys** in the menu. A lock shows at the top of the screen. The menu does not show it.

While the keys are locked:

- the tuning knob's turns, BAND, BW, MODE, the keypad, ENTER and the touch screen do nothing
- the volume knob still works
- the web page and the API still work, apart from `POST /api/key` and `POST /api/touch`

Hold the tuning knob for 2 seconds to unlock. A restart or a wake from sleep also unlocks.

## The volume knob

The volume knob goes from -60 dB, the quietest the tuner takes, to 0 dB. The first tenth of the travel covers -60 to -30 dB, and the rest covers -30 to 0 dB, where most listening happens.

When squelch is set to Manual, the volume knob sets the squelch level instead, and the volume stays where it was. The bottom of the travel then means the squelch is always open.

The volume knob works on every screen, and moving it wakes a dimmed screen.

## A dimmed screen

When the screen has dimmed, the first key press or knob turn only wakes it, and does nothing else. So you can wake the radio without changing the station. The volume knob is the exception: it changes the volume and wakes the screen. A touch on a dark screen does nothing and does not wake it.

The same first input also skips the boot screen, and closes the `Update Failed` screen.

## While it sleeps

Only a press of the tuning knob wakes the radio from sleep. The radio then starts again from the boot screen, and that press does nothing else.

## On the recovery screen

Only the tuning knob works: turn it to move between rows, and press it to choose. Every row but Calibrate Touch, Language and Exit & Start Radio asks for a second press.

## Audio cues

For using the radio without looking at it. Set **Controls > Audio Cues** to `Tones` or `Morse`.

| What happens | What you hear |
|---|---|
| Menu opened, or a group entered | A low tone, then a high one |
| Menu closed, or one step back | A high tone, then a low one |
| Cursor moved | A tick, higher further down the list |
| Value changed | A high tick for up, a low one for down |
| Band or tuning mode changed | A tick, higher further along the list |
| The battery is read at 20 % or less | A low tone, a longer one than the others |
| A digit keyed | A tick, higher for a higher digit. In `Morse`, the digit itself |
| The dial rests for 0.8 seconds on a new station, in `Tones` | One short beep |
| The dial rests for 0.8 seconds, in `Morse` only | The frequency in Morse, without the point: `1064` for 106.4 MHz, `1566` for 1566 kHz. In MEM mode the preset number comes first |

The Morse is at 20 words a minute. Moving the dial stops the Morse at once, and the new frequency is sent after the dial rests again. The tones also sound while a squelch holds the station back. A muted radio stays silent. The station is silent while the Morse plays. Nothing is sent while the radio seeks or scans or is in DX mode; after a seek or a scan the frequency you end on is sent.
