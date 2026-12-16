# Squirrelgotchi v1.0

**A Tamagotchi-style pocket squirrel that lives on the real Black River Trail in Watertown, NY.**
For the **M5Stack StickS3** and the **M5Stack Cardputer ADV**. Free to play.

Created by **[Squirrel Hunter XP](https://www.youtube.com/@SquirrelHunterXP)** · Built with **Claude**, by Anthropic

![Squirrelgotchi on the StickS3](images/cover-sticks3.png)

## What you do

- **Hatch** the mystery acorn: tap or shake it 3 times.
- **Feed, Clean, Rest and Explore** 21 real places: the Black River Trail, Thompson Park, Zoo New York, the Riverwalk, downtown Watertown and the edge of Fort Drum.
- **24 mini games** taught by the animals of the trail, such as Apache Patrol, Black River Dash, Trail Ride, Stab-Brake Hill, Snowball Fight, Ski Slalom, Whack-a-Mole, Two Coins and Tic-Tac-Toe with the crow.
- The world has **seasons**, snow, rain, day and night, and Fort Drum helicopters flying over.
- **Wardrobe** (hats and glasses), a **Journal** of your finds, and a **family tree** that goes on for generations.
- **MEET-UP:** turn it on in the menu, and squirrels nearby meet over Bluetooth. A friend's squirrel visits, teaches you a game and brings a gift. A StickS3 and a Cardputer can meet each other.
- **LINK GAMES:** with MEET-UP on, play a friend live: Tic-Tac-Toe, Acorn Tap Race, Two Coins Duel, Quick Draw and Trail Race. No pairing needed.

## Get it

**Easiest: M5Burner**, M5Stack's free flashing app. Search **Squirrelgotchi**, pick StickS3 or Cardputer, then press **Burn**.

**From the [Releases](../../releases) page:**

| File | For |
|---|---|
| `Squirrelgotchi_StickS3_v1.0.bin` | StickS3, full image (flash at 0x0) |
| `Squirrelgotchi_Cardputer_v1.0.bin` | Cardputer ADV, full image (flash at 0x0) |
| `Squirrelgotchi.Cardputer.ADV.Launcher.bin` | Cardputer ADV with Launcher (copy it to the SD card) |

> ⚠️ A full image erases the device, including anything saved on it. Back up first.

**Arduino IDE:** open `Squirrelgotchi/Squirrelgotchi.ino`. Install the M5Stack boards and the **M5Unified**, **M5GFX**, **M5Cardputer** and **NimBLE-Arduino** libraries. Then pick **M5StickS3** or **M5Cardputer** as the board and upload. One sketch works on both devices.

## Controls

**StickS3** (buttons named as printed):
- FRONT = Feed, hold FRONT = Explore
- SIDE = Clean, hold SIDE = Rest
- FRONT + SIDE = Menu

**Cardputer ADV:**
- F = Feed, E = Explore, C = Clean, R = Rest
- M or Esc = Menu
- Arrows move, Enter picks

Every mini game shows its own buttons at the bottom of the screen.

## Found a bug? Have an idea?

- 🐞 **Bug:** open an [Issue](../../issues/new/choose) and pick **Bug report**. Say which device you have and what happened.
- 💡 **Idea:** open an Issue and pick **Idea**, or post on the [Discussions](../../discussions) board.
- 🎥 **Made a video?** Put your YouTube review on Discussions and mention **@SquirrelHunterXP** in the video.

Code changes from other people aren't being taken right now. Please send bugs and ideas instead.

## License

Copyright © 2026 Squirrel Hunter XP. **All rights reserved.** You're free to download and play it, and to read the code. Copying, changing or re-releasing it needs permission. See [LICENSE](LICENSE).

Squirrelgotchi is a free fan game inspired by Tamagotchi. Tamagotchi is a registered trademark of BANDAI Co., Ltd. This game is not affiliated with or endorsed by BANDAI.
