52 CARDS  -  version @VERSION@
=============================

Shuffle a deck of 52 cards until it comes out in perfect order: Hearts from
2 up to Ace, then Diamonds, Clubs and Spades. Every deal pays points for the
cards that land in the right place. Spend them on upgrades that bend the
shuffle in your favour, until the impossible becomes likely.


STARTING THE GAME

  Windows   Double-click 52Cards.exe. If SmartScreen warns about an unknown
            publisher, choose "More info", then "Run anyway".

  Linux     Run ./52Cards. It needs glibc 2.28 or newer (any distribution
            from 2019 on) and OpenGL 3.3. To put it in your app menu, copy
            52cards.desktop to ~/.local/share/applications/ and 52cards.png
            to ~/.local/share/icons/hicolor/256x256/apps/ (edit the Exec line
            in the .desktop file if 52Cards is not on your PATH).


CONTROLS

  Mouse        Click Shuffle and the upgrades. Hold an upgrade to keep buying.
               Hover over anything (cards, upgrades, odds) for details.
  Space        Shuffle and deal
  1 - 8        Buy suit upgrades (1-4) and court-card upgrades (5-8)
  9            Buy Quick Hands (faster dealing)
  0            Buy Tidy Piles (stray cards join their own suit)
  A            Buy Auto-Deal, then switch it on and off
  Arrows, Tab  Move between buttons; Enter selects
  Esc          Menu (Esc again or Backspace goes back)
  F11          Full screen (Alt+Enter works too)
  F5           Reload your own art (see YOUR OWN ART)

  Gamepad      Stick or D-pad moves, A selects, B goes back, X shuffles,
               Y switches Auto-Deal, Start opens the menu.


AFTER THE FIRST PERFECT DECK

  Keep shuffling, or seal the deck (on the win screen, or Esc > Seal deck).
  Sealing starts a new deck from zero and pays Seals. Spend them in the
  Workshop on talents that last forever: more points, cheaper upgrades,
  Auto-Deal and faster hands from the start. After three sealed decks you
  can pick a House Rule for the next deck: a handicap that pays extra Seals
  and a new card back the first time you seal a deck under it. Your sealed
  decks and card backs are in the Collection (Esc menu or title screen).


YOUR OWN ART

  Most of the pictures in the game can be replaced with your own pixel art.
  The art folder has a template for each one, at its exact size and with
  guide lines. Draw a PNG, save it in the art folder under the name given,
  and press F5 in the game. Anything you haven't drawn yet keeps the
  built-in look. art/README.md lists the 22 pictures and explains each one,
  and art/guides/ has a labelled sheet for each.


YOUR SAVE

  The game saves by itself every 30 seconds, shortly after every purchase
  and when you quit. The previous save is kept as save.txt.bak.

  Windows   %APPDATA%\52 Cards\
  Linux     ~/.local/share/52cards/   (or $XDG_DATA_HOME/52cards/)
  macOS     ~/Library/Application Support/52 Cards/


COMMAND LINE

  --window WxH    open a window of this size
  --data DIR      keep the save and settings in DIR
  --no-audio      do not open an audio device
  --art DIR       take your own art from DIR in place of the art folder
  --no-art        use only the built-in art
  --version       print the version


Made with raylib (www.raylib.com), zlib/libpng license: see LICENSE-raylib.txt.
