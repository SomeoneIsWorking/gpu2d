# UI toolkit (`gpu2d::ui`)

A retained widget toolkit for menus and settings screens, drawn with `gpu2d::render`'s canvas. It
is title-neutral: the app supplies the theme's values, the face (`Typesetter`), the controller
glyphs (`Prompts`), the sounds and the input, and builds its screens from its own model.

## What it owns

| Concept | Where | Notes |
|---|---|---|
| Theme tokens | `theme.hpp` | Palette (the accent and the focus fill each one colour or a gradient, their inks, dividers, a card's shadow, the ground's wash; one left out, `none`, falls back to the plain look), how rows stand (`RowLook`: separate, or grouped in one card with dividers), spacing, shape (radii, outline, focus ring), type sizes, motion lengths; lengths in dp, `scale` pixels per dp |
| Input | `input.hpp` | `Action` (directions, Accept, Back, Secondary, Tertiary, tabs, Menu, Options for the focused thing's own menu, Search, and Erase and Submit for typing), `PointerEvent` (move, `Down` and `Up` around a gesture, a tap `Press`, a secondary press `Context`, wheel, and `Leave` when the pointer stops driving the app), `Hint` |
| Text and glyphs | `typesetter.hpp`, `text_fit.hpp` | The app's face and prompts behind two interfaces (`Typesetter::drawCentred` puts a line's middle on a point, `drawCentredOutlined` does it over an outline in another colour, `sizeForLineHeight` inverts `lineHeight`; `Prompts::bound` says whether the device in use has a control for an action now, while typing or not, and `Prompts::rest` which hint leads to those left out, which `Navigator::unboundHints` tells); UTF-8-safe fitting with an ellipsis (`fittedEnd` keeps a line's end, `fittedAround` keeps a place such as a caret in view) and stepping (`characterStart`, `nextCharacter`) and word wrapping that keeps line breaks |
| Ground | `ground.hpp` | `Ground`, `paintGround`: the ground from top to bottom with a wash from two corners, in one pass; `Backdrop` and an app's own ground draw it, to the window's edge where the safe area's is touched (`bled`) |
| Motion | `motion.hpp` | One clock (seconds the app sets per frame); `Tween` for screen fades and slides, `Follow`/`RectFollow` for scrolling and the focus ring |
| Widget tree | `widget.hpp` | `Widget` (stable id, measure, arrange, frame, paint, act, press, hints, `hover`, `wheel`, `context`, and `takesDrag`, `drag` and `release` for the pointer, `drawsFocus` for one that draws its own focus, and `takesText`/`type` for a widget typed into), `ViewState` (what outlives a rebuild: focus, the widget the pointer rests on, scrolls, the field being edited and its caret, the slider being adjusted and its level when that began), `ActContext`, `Painter` (with `hovered`), and `touch` in `LayoutContext` and `Painter` while the app shows touch controls |
| Layout | `layout.hpp` | `Column`, `Row` (`stackBelow(dp)` puts its children one under another across its width when it is narrower, for a portrait screen; when they are then taller than the row each gets the same share of its own height, so a list among them scrolls), `Stack`, `Grid`, `Card` (raised: drawn as a row, for a card on a card), `Column::join` (with grouped rows, rows that follow one another meet, dividers between them, on one card unless they already stand on one), `Backdrop`, `ButtonRow` (buttons at their own widths at its end, or one under another across it when they do not fit beside each other), `Centre` (a growing child takes its whole height; `widenFor` makes it as wide as a descendant needs, up to its frame), `Spacer`, `ScrollView` (a drag up or down moves it with the pointer and flings on release; a scroll bar whenever its content scrolls; its content stands in by the focus ring's reach, and from the bar when one shows, so a ring stays inside the view and off the bar); padding and spacing in dp |
| Scroll bar | `scroll_bar.hpp` | `scrollThumb` and `paintScrollBar`: the thumb for what a view shows of the whole (`ScrollSpan`, in pixels or items) along a track's long side, no shorter than 32 dp; `ScrollView` and an app's own grid draw it the same way |
| Widgets | `widgets.hpp` | `Label`, `SectionHeading`, `Button`, `CardButton` (a card holding a picture and caption that A presses, ticked when marked), `Item` (title, subtitle, value, a source chip, X and Y actions, A that asks first; the end takes what the title and subtitle leave, at least its share of the row and only its share beside a chip, so a value or choice shows whole unless the words and it cannot share the row, and so does a title a slider's track was sized beside), `Toggle`, `Choice` (list words apart from the row's value), `Slider` (adjusted only while held: A or a press holds it, its knob ringed and its number in the accent; a drag across sets the level under the pointer without holding it), `Progress` (a bar filled to a fraction, or sweeping while work has no measure), `Tabs` (a tab may draw an icon before its label, `Tab::mark`), `List`, `TextField` (a captioned line that takes typed text at a caret Left and Right move while it is edited; masked for a secret, wiped when it goes; A asks the app for an on-screen keyboard; Y clears it, prompted "Clear" while it holds text), `HintBar` (each prompt a 48 dp target a finger presses while touch controls show, drawn as its glyph and label alone; a stepping pair, Left and Right or LB and RB, a chevron each side of its label, a tap doing the nearer one), `Toast`, `CellGrid` (a grid or rail of the app's cells, which the app moves, places and draws: one focusable widget whose cells hold the focus; the pointer focuses a cell, a press on one is A and on a page control turns the page, a secondary press asks for the cell's menu, the wheel steps, a drag the app's cells take moves them), `TabDock` (tabs along a dock the app draws, never focused: LB and RB step them, a press chooses one, the pointer lights one) |
| Focus | `focus.hpp` | Spatial choice among boxes: nearest in a direction within a cone, overlap across the direction counting as straight ahead |
| Screens | `screen.hpp` | `Screen` (build, area, overlay, back, act, hints, initial focus), `Dialog` (its buttons each close it and do one thing; the one marked `exits` is what Back does; the theme's dialog width, wider for buttons that need it up to the screen less its padding, and its buttons stacked when even that is too narrow) and `confirm` (the one rule for a step that throws something away), `ChoiceList` |
| Stack | `navigator.hpp` | `Navigator`: a root (`setRoot`, the app's home: never popped, `atRoot` says it is in front, `active` that a screen stands above it), push, pop, replace, clear, `closeFrom` (a screen and all above it); chrome screens outside the stack (`addChrome`, `paintChrome`); input, pointer, text, hints and drawing walk it from the top; `typing` says a text field holds the focus, `editing` that it is being edited and `edit` starts or stops that, and `setKeyboard` is the app's on-screen keyboard; `setTouch` turns the touch controls on (`touch`); `layout` takes safe insets (a cutout, rounded corners) the screens and chrome lay out inside while backdrops fill the viewport |

## Data flow

Each frame the app calls `setTheme` (when its scale or palette changed), `setTime`, then
`layout(viewport, covered)`: every open screen builds its tree from the app's model, measures
and arranges it once, and the navigator settles focus and scroll on it. A screen whose
`revision` says what it builds from keeps its last tree while that, the theme, the room, the face
and glyphs and its view state stay the same, nothing on it moves and no input or stack change came
(each counted); the bars' prompts are part of what it builds from. `Dialog` and `ChoiceList` are
built only from what they were made with; `ModelRevision` gives a screen whose model does not count
its changes a revision from the values its build reads. Overlays lay out above the
bottom `covered` pixels a docked on-screen keyboard takes; full screens keep the whole viewport.
`paint(canvas)` then draws from the highest screen that covers the viewport upwards, reading the same frames that hit testing and
focus read; an app that draws its own layer between pages and overlays (a mapping editor, a
game) calls `paintPages` and `paintOverlays` around it instead, and `pagesVisible` says whether a
page above the root covers the window. Chrome screens (a top bar, a dock, a docked keyboard) are
built and arranged over the viewport after the stack and drawn by `paintChrome` wherever the app
puts them. Input (`act`, `pointer`, `text`) rebuilds the top screen first, so it acts on what the
model holds now; stack changes and focus moves asked for while input is handled are applied once
it is done, never under the widget handling it.

After `layout`, `print(fingerprint)` folds what `paint` and `paintChrome` would draw into a
`Fingerprint`: the theme, the face and glyphs (`Typesetter::print`, `Prompts::print`), and for
each drawn screen and chrome its presence, focus, hover, ring and tree. Each widget prints its
kind, id and frame, what it shows, then its children (`Widget::print`); one that draws from
anything else (an image, a clock while it moves) adds it, and one that changes every frame adds
`PrintContext::now`. Two frames that print alike draw alike, so an app leaves a frame that prints
as the last one undrawn. A row's or a tab's icon is a `Mark`: the function that draws it and an
identity (the icon's number) that the frame prints, so another icon redraws; with a `chip` colour it
stands white on a rounded chip of that colour.

## Invariants and rules

- A widget's id is stable across rebuilds. Focus, scroll offsets and the child a group last
  focused are kept in the screen's `ViewState` by id; a focused widget that goes away hands the
  focus to the nearest one where it stood, and one that content above it pushes out of its view is
  scrolled back into it.
- A direction moves within the innermost group around the focus that has something that way (a
  list, a tab strip), then the groups around it, then the whole screen: Up in a list reaches the
  row above even scrolled out of sight before anything past the list's edge.
- One behaviour per widget kind: A presses a button or item and flips a toggle; Left and Right
  step a choice; A opens a choice's options as a list; LB and RB step tabs from anywhere
  on the screen; focusing a tab chooses it. X and Y do a row's second and third actions when it
  names them. A horizontal tab strip wider than its frame scrolls the chosen tab into view; a tab
  label is never cut short.
- A focused slider is a row like any other: Left and Right move the focus. A, or a press on the
  row, holds it (`ViewState::adjusting`): Left and Right step it, its knob is ringed and its number
  drawn in the accent. A lets it go keeping the level; Back lets it go putting back the level it
  had when held, as a cancelled change, so a live setting (a volume) returns to where it was. A
  press on the track sets the level and holds it; the focus leaving lets it go keeping the level.
- A step that throws something away asks first, one rule: `confirm` (the action focused: A, A does it; Back cancels); an item's
  `confirmFirst` puts it in front of its A.
- With a focus fill in the palette a focused row, tab or button is filled with it, its words and end in
  `onFocus`, and draws no ring (`Theme::fillsFocus`, `Theme::rowInk`); without one the ring stays.
- Back goes to the focused widget, then the screen (`back` may stay and handle it, e.g. to ask
  first), else pops the screen. A press outside an overlay's card is Back.
- Moving focus into a group lands on its preferred child, else the one it last focused, else its
  first visible child. Up or Down with nothing further to focus scrolls the view holding the focus
  a row.
- Scrolling eases the focus into view with the section spacing as margin; the first focusable
  reveals the top, the last the end. A view that gets shorter, as touch controls take room, brings
  the focus back. Focus the pointer moved scrolls nothing.
- The top screen's own hint bars, or every bar when it has none (an overlay over a page),
  show the top screen's prompts; the bars under a screen that has its own stay empty, so none
  shows dimmed below an overlay's card. The prompts: the focused widget's, then the screen's ones
  not already named, less those naming an action the app's `Prompts::bound` says the device cannot do
  now; Back stands first. A bar too narrow for all of them drops the last ones. A press
  on a prompt performs its action.
- Typed text goes to the focused widget's `type`, then the screen. A text field is being edited
  from A, typed text or Erase (or the app's `Navigator::edit(true)`) until the focus leaves it,
  Submit or `edit(false)`; editing starts with the caret at the end. While edited, Left and Right
  move the caret one UTF-8 character (taken even at either end, so the focus stays), typed text
  goes in at the caret and Erase removes the character before it; Up and Down still leave the
  field. Not edited, Left and Right move the focus as anywhere else. Tertiary empties it, Submit
  does its `onSubmit`; it refuses text past its limit whole. The caret and the field being edited
  live in the screen's `ViewState`, so they outlive the rebuild each change makes; the line shows
  the stretch around the caret (`fittedAround`: its end, else its start, else what ends at the
  caret between ellipses). The app owns the keyboard: A on a field calls the `setKeyboard` hook,
  and the app keeps its keyboard up while `editing` holds.
- The pointer reaches the chrome first, the last added first, wherever one of its widgets is; a
  press there acts on the stack at once. Elsewhere it reaches the top screen: a move focuses the
  focusable widget under it and calls its `hover`, lighting it in `ViewState::hovered`; a press
  focuses and presses it; a secondary press focuses it and calls its `context`, else it is the
  focused widget's Secondary; the wheel scrolls the scroll view under it, else goes to the focused
  widget's `wheel`; `Leave` clears what is lit.
- Touch and the mouse's primary button are one gesture, `Down` to `Up`, read by the navigator: up
  within the touch slop (8 dp) is a tap, which is a press where it went down; held still for the
  long-press time (400 ms, checked as each frame lays out) it is a secondary press there, and the
  `Up` after it does nothing; moved past the slop it is a drag, offered once to the widgets under
  where it went down, innermost first: the first whose `takesDrag` says yes gets every move
  (`drag`) and the end (`release`, with the speed it was let go at); a scroll view that can
  scroll takes one more down than across, follows the pointer and carries on for the fling time
  at that speed. A drag that starts on the chrome does nothing. While a press is down, moves
  light nothing.
- While touch controls show (`setTouch`), every hint bar is a row of buttons at least the touch
  target (48 dp) tall, and every scroll view that can scroll draws a bar at its right edge.
- The root stays: Back on it goes to its screen's `back` and never pops it, and `pop`, `clear` and
  `closeFrom` leave it.
- LB and RB step the top screen's `Tabs`, else its `TabDock`, else a `TabDock` in the chrome.
- Sounds are the app's callbacks for a focus move, an activation and Back.

## Checking it

`ctest --test-dir build/agent -R ui_` runs the layout, navigator, widget, cell grid and tab dock
tests against fake
text and prompts (no GPU). In an app, drive the screens through its own input path and read the
navigator's `focused()` and `screens()`; openSU's control channel reports them as `screen` and
`screenFocus` and takes `POST /pointer`.
