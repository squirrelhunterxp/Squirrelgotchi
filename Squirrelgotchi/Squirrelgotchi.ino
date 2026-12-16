/*
 * SQUIRRELGOTCHI  -  Version 1.0
 * Copyright (c) 2026 Squirrel Hunter XP. All rights reserved. See LICENSE.
 * by Squirrel Hunter XP (YouTube: Squirrel Hunter XP Adventures)
 * A Tamagotchi-style pocket squirrel on the Black River Trail, Watertown, New York.
 * Code, art and music created using Claude AI.
 *
 * ONE sketch for two devices: M5Stack StickS3 and M5Stack Cardputer ADV.
 * Everything is in this ONE file (Black River Dash has its own section inside).
 *
 * HOW TO UPLOAD
 *   The game finds out which device it is on by itself.
 *   StickS3      : Tools > Board > M5StickS3, then Upload.
 *   Cardputer ADV: Tools > Board > M5Cardputer, then Upload.
 *   Libraries (install once, both devices): M5Unified, M5GFX, M5Cardputer, NimBLE-Arduino (MEET-UP).
 *   Version 1.0 starts a brand-new save (a new Nutty family). Later updates keep it.
 *
 * STICKS3 CONTROLS  (A = front button, B = side button)
 *   (StickS3 buttons are named as printed: A = FRONT, B = SIDE)
 *   Acorn       : tap A or B, or shake, 3 times to hatch
 *   Main screen : A = Feed          hold A = Explore (winter: dig out)
 *                 B = Clean         hold B = Rest
 *                 A + B = Menu
 *   Menus       : B = next   hold B = previous   A = pick   A + B = close
 *   Mini-games  : each game shows its own buttons at the bottom of the screen.
 *                 A + B = "Quit game?" (you keep the nuts you earned)
 *   First press when the screen is dim or dark only wakes it. When the circles
 *   are hidden, the next press shows them. Then buttons do things.
 *
 * CARDPUTER ADV KEYS  (always wide)
 *   Main screen : F Feed  E Explore  C Clean  R Rest  M or Esc = Menu
 *                 (Enter and Space do nothing on the main screen, so they never feed by accident)
 *   Everywhere  : Enter pick (Space only in games that need it), arrows ( ; . , / ) move, Esc ( ` ) back
 *   Top-right button: opens/closes the menu, and asks "Quit game?" in games.
 *
 * SQUIRREL HUNTER XP'S GAMES (only he teaches them, when he rides by)
 *   Trail Ride      : A jump (off a ramp, hold A to spin), hold B duck/slow down. Cardputer: Space, . (period)
 *   Stab-Brake Hill : A brake in short stabs, B bell. Cardputer: Space brake, B or / bell
 *
 * BOOT SOUND: the Apache warning (recorded by Squirrel Hunter XP) plays at every power-on and wake.
 *   It's a sound effect, so Music Off doesn't silence it; Volume 0 does.
 *
 * POWER MENU > Sleep: the squirrel naps while the device sleeps (time away is
 *   played at the slow nap rate when it wakes). Cutting the power fully just
 *   pauses the game.
 *
 * NOTE: no function uses a custom enum/struct in its signature. The Arduino
 * IDE writes prototypes above your types, which breaks that.
 */

#include <M5Unified.h>
#include <M5Cardputer.h>
#define HAS_CP_LIB 1
bool IS_CARDPUTER = false;      // set at start-up
#include <Preferences.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#ifndef SG_TEST
#include <time.h>
#include <esp_sleep.h>
#endif

#define DEV(cp, st) (IS_CARDPUTER ? (cp) : (st))

// ============================================================ SETTINGS BLOCK
// Pace numbers are for the FAST game speed. NORMAL speed multiplies every one
// of them by PACE_NORMAL. Game speed is picked at New Game and locked.
// TEST MODE: set to 1 to unlock every mini-game (no energy cost, no season locks). Keep 0 for the real game.
#define TEST_ALL_GAMES 0
#if TEST_ALL_GAMES
static const char* GAME_VERSION = "Version 1.0 TEST";
#else
static const char* GAME_VERSION = "Version 1.0";
#endif
static const float PACE_NORMAL     = 5.0f;

static const float HUNGER_EMPTY_S  = 2400;   // full -> empty
static const float HAPPY_EMPTY_S   = 3600;
static const float CLEAN_EMPTY_S   = 4800;
static const float ENERGY_EMPTY_S  = 3600;
static const float NAP_REFILL_S    = 7200;   // away/asleep: Energy refills in 2 h
static const float ASLEEP_SLOWDOWN = 15;     // away/asleep: everything else 15x slower

static const float HEALTH_HUNGER_S = 1200;
static const float HEALTH_SAD_S    = 2400;
static const float HEALTH_DIRT_S   = 3600;
static const float HEALTH_REFILL_S = 600;

static const float BORED_CAP50_S   = 1800;
static const float BORED_CAP25_S   = 3600;
static const float BORED_CAP0_S    = 5400;
static const float CLEAN_ATTENTION_S = 600;

static const float BABY_GROW_S  = 90;
static const float KID_GROW_S   = 180;
static const float TRAIL_DAY_S  = 180;       // one trail day (2/3 day, evening, night)
static const int   SEASON_DAYS  = 7;         // trail days per season
static const int   ELDER_DAY    = 10;        // grey whiskers from this trail day
static const int   OLD_AGE_DAY  = 13;        // + one day for each of 3 sicknesses avoided
static const float HYPER_S      = 300;

static const uint32_t BARS_HIDE_MS   = 30000;   // circles hide after 30 s
static const uint8_t  MUSIC_MEL_VOL  = 70;      // music loudness 0-255 (sound effects play at full)
static const uint8_t  MUSIC_BASS_VOL = 45;
static const uint32_t DIM_MS         = 30000;   // the screen dims one step after 30 s idle
static const uint32_t OFF_MS         = 60000;   // and goes dark after 1 min (battery: screen-on lasts ~4 h on the StickS3)
static const uint32_t FRAME_MS       = 40;
static const float    SHAKE_THRESH   = 1.4f;
static const int      SHAKE_CHANCE   = 20;      // % of shakes that start a surprise
static const int      SHAKES_PER_DAY = 3;
static const int      HATCH_TAPS     = 3;
static const int      BRI_VAL[5]     = {0, 30, 80, 150, 255};
static const int      VOL_VAL[6]     = {0, 30, 60, 95, 130, 170};   // Volume Off,1..5

// helicopters (average minutes between flyovers on the main screen)
static const float HELI_MIN_NORMAL = 15.0f;
static const float HELI_MIN_DRUM   = 4.0f;
static const int   HELI_ACT_PCT    = 4;         // % of activities with a flyover
static const int   HELI_ACT_DRUM   = 20;
static const float PEOPLE_MIN      = 3.0f;      // people on the trail, normal day
static const int   CAMEO_ONE_IN    = 20;        // Squirrel Hunter XP: 1 in 20 people
static const int   LEGEND_ONE_IN   = 50;

// StickS3 deep sleep wakes on the front button. Change if your board differs.
static const int   STICK_WAKE_GPIO = 11;
static const int   CP_WAKE_GPIO    = 0;

int SCR_W = 135, SCR_H = 240;
int SCW = 135;

// ============================================================ MODES
const int M_MAIN = 0, M_ACT = 1, M_HATCH = 2, M_CARD = 4, M_SPLASH = 5;
const int M_SHAKEEV = 6, M_MENU = 7, M_STATUS = 8, M_ABOUT = 9, M_CONFIRM = 10;
const int M_WARD = 11, M_CALIB = 12, M_GAME = 13, M_DEAD = 17, M_TURN = 18;
const int M_JOURNAL = 19, M_SECRET = 20, M_ROLL = 21, M_WIPE = 22, M_MEET = 23, M_LINK = 24;

// ============================================================ COLORS
constexpr uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}
const uint16_t C_SKY    = rgb(120, 190, 235);
const uint16_t C_SKYEVE = rgb(240, 160, 110);
const uint16_t C_NIGHT  = rgb(15, 20, 60);
const uint16_t C_SKYRAIN= rgb(130, 140, 160);
const uint16_t C_SKYSNOW= rgb(185, 195, 215);
const uint16_t C_HILL   = rgb(110, 165, 150);
const uint16_t C_RIVER  = rgb(60, 130, 200);
const uint16_t C_RIVERL = rgb(170, 215, 245);
const uint16_t C_GRASS  = rgb(70, 150, 60);
const uint16_t C_TRAIL  = rgb(160, 122, 80);
const uint16_t C_TRAILD = rgb(130, 98, 62);
const uint16_t C_PAVE   = rgb(120, 120, 125);
const uint16_t C_TREE   = rgb(30, 110, 55);
const uint16_t C_TREE2  = rgb(50, 140, 70);
const uint16_t C_HEML   = rgb(25, 85, 60);
const uint16_t C_MAPLE  = rgb(70, 150, 60);
const uint16_t C_MAPLE2 = rgb(235, 130, 40);
const uint16_t C_BEECH  = rgb(120, 175, 80);
const uint16_t C_BIRCHL = rgb(170, 200, 80);
const uint16_t C_TRUNK  = rgb(110, 72, 40);
const uint16_t C_TRUNKD = rgb(80, 50, 28);
const uint16_t C_GREYTR = rgb(165, 165, 160);
const uint16_t C_PALE   = rgb(235, 232, 220);
const uint16_t C_BELLY  = rgb(252, 226, 180);
const uint16_t C_PINK   = rgb(245, 150, 150);
const uint16_t C_DARK   = rgb(40, 25, 15);
const uint16_t C_NUT    = rgb(205, 152, 80);
const uint16_t C_NUTL   = rgb(235, 195, 125);
const uint16_t C_CAP    = rgb(120, 76, 38);
const uint16_t C_CAPD   = rgb(85, 52, 26);
const uint16_t C_CHIP   = rgb(165, 105, 62);
const uint16_t C_ORANGE = rgb(255, 150, 40);
const uint16_t C_LEAF1  = rgb(90, 170, 60);
const uint16_t C_LEAF2  = rgb(180, 150, 50);
const uint16_t C_RED    = rgb(215, 50, 50);
const uint16_t C_GOLD   = rgb(255, 215, 60);
const uint16_t C_GLOW   = rgb(255, 245, 170);
const uint16_t C_JAY    = rgb(70, 120, 220);
const uint16_t C_ROCK   = rgb(130, 130, 135);
const uint16_t C_SNOW   = rgb(245, 248, 255);
const uint16_t C_SNOWS  = rgb(205, 215, 235);
// trail-sign UI
const uint16_t C_MENU   = rgb(28, 58, 44);    // sign green
const uint16_t C_MENUHI = rgb(52, 100, 72);
const uint16_t C_WOOD   = rgb(96, 64, 38);
const uint16_t C_WOODD  = rgb(64, 42, 24);
const uint16_t C_CREAM  = rgb(250, 236, 196);
const uint16_t C_SIGNBAR= rgb(40, 82, 60);
const uint16_t C_DIM    = rgb(160, 185, 170);
// card colors by type
const uint16_t K_TRAIL  = rgb(40, 82, 60);
const uint16_t K_GOLD   = rgb(120, 92, 20);
const uint16_t K_OOPS   = rgb(150, 70, 30);
const uint16_t K_LEGEND = rgb(90, 50, 130);
const uint16_t K_GROW   = rgb(40, 80, 140);
const uint16_t K_SKY    = rgb(80, 90, 50);
const uint16_t K_TIP    = rgb(35, 85, 150);
const uint16_t COL_HUNGER = TFT_RED;
const uint16_t COL_HAPPY  = TFT_YELLOW;
const uint16_t COL_ENERGY = TFT_CYAN;
const uint16_t COL_CLEAN  = TFT_GREEN;

// ============================================================ GAME LIST
// Every mini-game. Squirrels LEARN games; a game never shows until learned.
const int G_SHELL = 0, G_MEMORY = 1, G_HIDE = 2, G_COINS = 3, G_DICE = 4, G_WHACK = 5, G_HERON = 6;
const int G_RACE = 7, G_MONTE = 8, G_CATCH = 9, G_LOGHOP = 10, G_SIMON = 11, G_FOX = 12;
const int G_SKIP = 13, G_TTT = 14, G_PEEPER = 15, G_SNOW = 16, G_DROP = 17, G_DASH = 18;
const int G_SKI = 19, G_SLING = 20, G_APACHE = 21, G_TRAIL = 22, G_KART = 23;
#define NG 24
#define NG_SAVE 32          // saved arrays have room for future games (saves keep working)

struct GameInfo {
  const char* line1; const char* line2;   // big name, shown on two lines when long
  const char* desc;                       // small line under it
  const char* teacher;                    // who teaches it
  uint8_t minStage;                       // 1 baby, 2 kid, 3 adult
  uint8_t energy;                         // energy cost, paid when the game starts
  uint8_t rare;                           // 1 = rarely learned
  uint8_t tipLesson;                      // which safety lesson its tips come from (255 = any)
};
// lessons: 0 biking 1 crossings 2 river 3 wildlife 4 plants 5 bugs 6 weather 7 winter
//          8 visible 9 buddies 10 dogs 11 clean 12 fair play
static const GameInfo GAMES[NG] = {
  {"CHIPMUNK",   "SHELL GAME",   "Find the acorn!",          "a chipmunk",          1,  5, 0, 255},
  {"CHICKADEE",  "MEMORY MATCH", "Find the pairs",           "a chickadee",         1,  5, 0, 3},
  {"OWL",        "HIDE & SEEK",  "Where did it hide?",       "a barred owl",        1,  5, 0, 3},
  {"OTTER",      "TWO COINS",    "Call the two coins",       "a river otter",       1,  3, 0, 255},
  {"PORCUPINE",  "ONE DIE",      "Even, odd, high or low?",  "a porcupine",         1,  3, 0, 255},
  {"WOODCHUCK",  "WHACK-A-MOLE", "Boop the noses",           "a woodchuck",         1,  6, 0, 3},
  {"HERON",      "FISHING",      "Press when a fish swims under", "a great blue heron", 1, 4, 0, 2},
  {"PORCUPINE",  "TRAIL RACE",   "Roll and race the trail",  "a porcupine",         1,  3, 0, 1},
  {"RACCOON",    "MONTE",        "Find the acorn card!",   "a masked raccoon",    2,  5, 0, 255},
  {"TURKEY",     "NUT CATCH",    "Catch nuts, dodge cones",  "a wild turkey",       2, 10, 0, 3},
  {"BEAVER",     "LOG HOP",      "Hop the Black River logs", "a beaver",            2, 10, 0, 2},
  {"WOODPECKER", "SIMON SAYS",   "Copy the taps",            "a woodpecker",        2,  5, 0, 3},
  {"FOX",        "RED LIGHT",    "Sneak, then hold still",   "a red fox",           2,  8, 0, 1},
  {"MUSKRAT",    "STONE SKIP",   "Skip stones on the river", "a muskrat",           2,  5, 0, 2},
  {"CROW",       "TIC-TAC-TOE",  "Beat the clever crow",     "a crow",              2,  3, 0, 255},
  {"SPRING PEEPER","CHORUS",     "Sing on the beat",         "the spring peepers",  2,  5, 0, 6},
  {"HAZELNUT'S", "SNOWBALL FIGHT","Dodge Hazelnut's snowballs","Hazelnut",          2, 10, 0, 7},
  {"BLUE JAY",   "ACORN DROP",   "Catch them, beat the jay", "a blue jay",          3,  8, 0, 3},
  {"BLACK RIVER","DASH",         "Run the trail!",           "a speedy chipmunk",   3, 20, 0, 0},
  {"SNOWSHOE HARE","SKI SLALOM", "Ski the Thompson Park hill","a snowshoe hare",    3, 12, 0, 7},
  {"PHOENIX",    "SLING LOAD",   "Drop the acorn crate",     "a Chinook crew",      3, 10, 1, 6},
  {"APACHE",     "PATROL",       "Fly with Squirrel Hunter XP", "an Apache crew",   3, 15, 1, 6},
  // rare == 2: only Squirrel Hunter XP teaches these (when he rides by)
  {"TRAIL",      "RIDE",         "Ride the e-bike with Chestnut", "Squirrel Hunter XP", 2, 12, 2, 0},
  {"STAB-BRAKE", "HILL",         "Acorn kart down Thompson hill", "Squirrel Hunter XP", 3, 10, 2, 0},
};

// ============================================================ NAMES
// Rolled when the acorn appears, then locked. Never chosen.
static const char* const NAMES[] = {
  // girls 0..7
  "Hazel", "Nutmeg", "Almond", "Coco", "Pinyon", "Kola", "Ginkgo", "Shelly",
  // boys 8..16
  "Walnut", "Hickory", "Butternut", "Beechnut", "Filbert", "Brazil", "Mac", "Shaggy", "Pistachio",
  // either 17..20
  "Peanut", "Acorn", "Pecan", "Cashew",
  // honor names 21 (boy) 22 (girl): named after Chestnut
  "Chet", "Chessie"
};
const int NAME_GIRL0 = 0, NAME_GIRLN = 8, NAME_BOY0 = 8, NAME_BOYN = 9, NAME_ANY0 = 17, NAME_ANYN = 4;
const int NAME_CHET = 21, NAME_CHESSIE = 22, NAME_COUNT = 23;

// ============================================================ JOURNAL
const int J_GIANT = 0, J_BUCK = 1, J_BOTH = 2;                          // legendaries
const int J_SHXP = 3, J_SHXPWALK = 4, J_SHXPRAIN = 5, J_CHESTNUT = 6, J_HAZELNUT = 7;   // cameos
const int J_APACHE = 8, J_BLACKHAWK = 9, J_CHINOOK = 10, J_FALCON = 11, J_EAGLE = 12;   // sky
const int J_PT = 13, J_HOLIDAY = 14, J_SLED = 15, J_SNACK = 16, J_TURTLE = 17, J_FISH = 18;
const int J_DUCKS = 19, J_CHASE = 20, J_WAVE = 21, J_LITTER = 22;                       // trail
const int J_GOLDACORN = 23, J_DICEGOLD = 24, J_GOLDCOIN = 25, J_EDGECOIN = 26, J_HOLE = 27, J_STASH = 28; // treasures
const int J_SEASON = 29, J_WINTER = 30, J_MELT = 31, J_DIGOUT = 32, J_SNOWMAN = 33;     // seasons
const int J_AREA51 = 34, J_VORTEX = 35, J_TIMETRAVEL = 36, J_UFO = 37;                 // Thompson Park mysteries
const int J_ZOO = 38, J_SPLASHPAD = 39, J_PICNIC = 40, J_GREYS = 41, J_FAMSTORY = 42, J_GAZEBO = 43;
#define NJ 44
#define NJ_SAVE 64          // saved arrays have room for future journal entries
struct JInfo { const char* name; uint8_t page; };
// pages: 0 Legendaries 1 Cameos 2 Sky Log 3 Trail Log 4 Treasures 5 Seasons
static const JInfo JOURNAL[NJ] = {
  {"Giant Squirrel", 0}, {"Big Buck-Tooth Squirrel", 0}, {"Chestnut AND Hazelnut", 0},
  {"Squirrel Hunter XP riding", 1}, {"Squirrel Hunter XP walking", 1}, {"The rain dash", 1},
  {"Chestnut", 1}, {"Hazelnut", 1},
  {"Dragon (Apache)", 2}, {"Knighthawk (Black Hawk)", 2}, {"Phoenix (Chinook)", 2}, {"Falcon", 2}, {"Bald eagle", 2},
  {"Soldiers running PT", 3}, {"Holiday on the trail", 3}, {"Sledding at Thompson Park", 3},
  {"Dropped snack", 3}, {"Turtles sunning", 3}, {"Jumping fish", 3}, {"Ducklings", 3},
  {"Squirrels chasing", 3}, {"A kid waved", 3}, {"Trail clean-up", 3},
  {"Golden acorn", 4}, {"Golden Acorn (dice 2 or 12)", 4}, {"Golden coin", 4}, {"Coin on its edge", 4},
  {"The secret hole", 4}, {"Big stash", 4},
  {"Seasons lived", 5}, {"Winters", 5}, {"Melt days", 5}, {"Dug out of the snow", 5}, {"Snowmen built", 5},
  {"Watertown's Area 51", 3}, {"Went through the Vortex", 4}, {"Came back from long ago", 0}, {"UFO over Thompson Park", 0},
  {"Zoo New York", 3}, {"Splash pad", 3}, {"Picnic crumbs", 3}, {"Grey whiskers at Midtown", 3},
  {"Family stories heard", 3}, {"Downtown gazebo", 3},
};
static const char* const JPAGES[] = {"LEGENDARIES", "CAMEOS", "SKY LOG", "TRAIL LOG", "TREASURES", "SEASONS",
                                     "GAMES", "NEST", "TRAIL TIPS", "TRAIL FACTS", "NUTTY FAMILY", "BADGES"};
#define NJPAGE 12

// ---- one-time explainers (once per family), shown again on the Trail Facts page
const int EX_HELI = 0, EX_PT = 1, EX_VR = 2, EX_CHESTNUT = 3, EX_HAZELNUT = 4, EX_SNOWED = 5, EX_NUTTY = 6;
const int EX_AREA51 = 7, EX_LAMP = 8, EX_SHXP = 9;
#define NEX 10
static const char* const EX_TITLE[NEX] = {"What's that up there?", "Who's running by?", "Where's Squirrel Hunter XP?",
  "Chestnut's ears", "Hazelnut", "Snowed in!", "The legend of Nutty", "Watertown's Area 51", "The lamp is on",
  "Who is Squirrel Hunter XP?"};
static const char* const EX_TEXT[NEX] = {
  "That's a helicopter from Fort Drum, the Army base right next to the Black River Trail. They fly over the trail all the time!",
  "Those are soldiers from Fort Drum, right next to the Black River Trail. They run together to stay strong. It's called PT!",
  "When the weather is bad, Squirrel Hunter XP stays home and flies the Apache in virtual reality on his computer!",
  "Why the orange tape? Chestnut saw a Doberman puppy with taped ears and wanted pointy ears too... all because his friend Hazelnut has long fancy ear tufts!",
  "Hazelnut is a red squirrel. Red squirrels grow long ear tufts in winter, and Hazelnut LOVES snowball fights.",
  "Snow piled over the exit holes. Squirrels don't hibernate: they stay cozy in the den and eat from their stash.",
  "Nutty was famous for forgetting where he buried his acorns. Legend says his favorite helicopter was the Apache, and he dreamed of riding in its front seat.",
  "In 2013 the city put up a sign in Thompson Park: Watertown's Area 51, the Thompson Park Vortex. The story goes that people step into it, vanish, and pop out somewhere else in the park!",
  "When the lamp in the den comes on, little squirrels come home. In the morning it's out the door to go have fun. Grown-ups may stay out after dark.",
  "A retired U.S. Army veteran who rides the Black River Trail on his e-bike every day, any time, rain or shine. A latchkey kid who never stopped exploring.",
};

// ============================================================ SAFETY LESSONS
struct Tip { uint8_t lesson; const char* text; };
static const char* const LESSONS[13] = {"Biking", "Crossings", "River", "Wildlife", "Plants", "Bugs",
  "Weather", "Winter", "Be seen", "Buddies", "Dogs", "Keep it clean", "Fair play"};
static const Tip TIPS[] = {
  {0, "Always wear your helmet when you ride."}, {0, "Ride on the right side of the trail."},
  {0, "Say \"on your left!\" when you pass someone."}, {0, "Ring your bell so people know you're coming."},
  {0, "Slow down around walkers and dogs."}, {0, "Keep both hands on the handlebars."},
  {1, "Stop and look both ways where the trail crosses a road."}, {1, "Walk your bike across busy crossings."},
  {2, "Stay back from the edge. The Black River is fast and strong."}, {2, "Never swim in the river."},
  {2, "Stay off the ice in winter. It can be thin."}, {2, "Don't climb on wet rocks near the water."},
  {3, "Give animals space. Watch, don't chase."}, {3, "Don't feed wild animals people food."},
  {3, "Never touch a baby animal. Its mom is close by."},
  {4, "Leaves of three, let it be! (poison ivy)"}, {4, "Don't touch or eat wild mushrooms."},
  {5, "Check for ticks after walking in tall grass."}, {5, "Long pants help keep ticks away."},
  {6, "Hear thunder? Head inside."}, {6, "Bring water on hot days."}, {6, "Wear sunscreen on sunny days."},
  {7, "Dress warm in layers, with hat and gloves."}, {7, "Watch for ice on the trail."},
  {8, "Wear bright colors so people can see you."}, {8, "Use a light if it's getting dark."},
  {9, "Always go with a grown-up or a buddy."}, {9, "Tell someone where you're going."},
  {10, "Keep dogs on a leash."}, {10, "Ask before you pet someone's dog."},
  {11, "Carry out your trash, or use a trash can."}, {11, "Leave flowers and rocks for others to enjoy."},
  {12, "Playing fair is more funzzies."}, {12, "Cheaters skip the best part: earning it!"},
  {12, "Squirrel Hunter XP rule: play fair, have funzzies."},
  {0, "Going downhill? Stab-brake: squeeze, let go, repeat. Don't ride the brakes."},
  {0, "Never chase a runaway bike. You'd have to go even faster."},
};
#define NTIPS ((int)(sizeof(TIPS) / sizeof(TIPS[0])))

static const char* const GAME_TIPS[] = {
  "Hold the side button to go back in menus.",
  "Squirrels save nuts for winter. Keep a stash!",
  "Grey whiskers mean your squirrel is getting old.",
  "Animals on the trail teach new games.",
  "Check the Journal to see everything you've found.",
  "Rest at night: naps refill more Energy.",
  "Clean squirrels stay healthy.",
  "Fill every circle to help a sick squirrel.",
  "The Fort Drum side has the most helicopters.",
  "Treasures your squirrel finds stay in the family den.",
  "When the den lamp comes on, little squirrels come home.",
  "Squirrel Hunter XP rides by now and then. He might teach a game!",
};
#define NGTIPS ((int)(sizeof(GAME_TIPS) / sizeof(GAME_TIPS[0])))

// ============================================================ WARDROBE
struct Ward { const char* name; uint8_t tier; uint8_t price; uint8_t season; uint8_t look; };
// tier 0 baby 1 kid 2 adult 3 grey 4 seasonal 5 legendary (earned only)
// season: 255 any, else 0 spring 1 summer 2 fall 3 winter
static const Ward WARD[] = {
  {"Little bow",        0,  3, 255, 0}, {"Tiny acorn cap",   0,  5, 255, 1}, {"Leaf bib",        0,  4, 255, 2},
  {"Red scarf",         1, 12, 255, 3}, {"Red shades",       1, 18, 255, 4}, {"Pinecone cap",    1, 15, 255, 5},
  {"Blue bandana",      1, 10, 255, 6},
  {"Squirrel-ear beanie",2, 40, 255, 7}, {"Little backpack", 2, 35, 255, 8}, {"Bike helmet",     2, 30, 255, 9},
  {"SHXP squirrel hat", 2, 60, 255, 10},
  {"Reading glasses",   3, 25, 255, 11}, {"Cozy sweater",    3, 40, 255, 12},
  {"Flower crown",      4, 15, 0, 13},   {"Sun hat",         4, 20, 1, 14}, {"Pumpkin hat",     4, 25, 2, 15},
  {"Earmuffs",          4, 20, 3, 16},
  {"Giant Squirrel plush",5, 0, 255, 17}, {"Golden Acorn necklace",5, 0, 255, 18},
  {"Riding-squirrel suit",5, 0, 255, 19}, {"Buck-tooth suit",  5, 0, 255, 20},
  {"Latchkey necklace", 1,  8, 255, 21}, {"Alien antennae",   5, 0, 255, 22},
};
#define NWARD ((int)(sizeof(WARD) / sizeof(WARD[0])))
const int W_PLUSH = 17, W_NECKLACE = 18, W_SUIT1 = 19, W_SUIT2 = 20, W_KEY = 21, W_ALIEN = 22;

// ============================================================ NEST
static const char* const NEST_STUFF[] = {"Dry leaves", "Moss", "Bark strips", "Soft grass", "A feather", "Milkweed fluff"};
static const char* const NEST_TREASURE[] = {
  "Golf ball (Thompson Park course)", "Fishing bobber", "Lost mitten", "Bottle cap", "Blue jay feather",
  "Snail shell", "Shiny pebble", "Tennis ball", "A single lost sock", "Pretty maple leaf", "Pine cone", "Robin's egg shell"};
#define NNEST 12

// ============================================================ SAVED DATA
#define TREE_MAX 30
struct TreeEntry { uint8_t name, girl, fur, cause, age, hl; uint16_t gen;
                   uint8_t favPlace, favGame; uint16_t favBest; uint8_t spare[4]; };   // fav*: for family stories
struct FamData {                 // the family and the trail: lasts across generations
  uint8_t  speed;                // 0 Fast, 1 Normal (locked)
  uint16_t generation;
  uint32_t famSeed;              // weather, crowds, holidays
  float    worldSec;             // trail time, game seconds since the family began
  int32_t  nuts;
  uint16_t nestStuff;
  uint16_t nestTreasure;         // bits
  uint16_t jcount[NJ_SAVE];
  uint8_t  jfirstGen[NJ_SAVE];
  uint8_t  tipFound[8];          // 64 bits
  uint8_t  gtipIdx;
  uint16_t explained;            // EX_ bits
  uint8_t  badges;               // 1 Trail Legend, 2 Long Line
  uint16_t best[NG_SAVE][3];     // easy/normal/hard best
  uint32_t namesUsed;
  uint8_t  treeN;
  TreeEntry tree[TREE_MAX];
  uint8_t  place;
  uint32_t sceneSeed;
  uint8_t  rolledGen5;
  uint8_t  pad[3];
  uint8_t  spare[64];             // room for future updates (keeps saves working)
};
struct PetData {                 // this squirrel
  float hunger, happy, energy, cleanS, health, growSec, ageSec, noPlaySec, hyperLeft;
  int8_t stage, dead, isGirl, fur, sickTimes, pad0;
  uint8_t nameId, buriedNut;
  uint32_t destiny;
  uint8_t restartUsed, holeFound, oldWarned, dying;
  uint32_t known;                // game bits learned
  uint8_t plays[NG_SAVE];
  int8_t  teachLater;            // game a cousin teaches when old enough (-1 none)
  uint8_t pad1;
  uint32_t owned, worn;          // wardrobe
  int16_t capDay, nutsToday, shakesToday, buyDay;
  int16_t peopleIdx, findIdx, learnIdx, digFails;
  uint16_t jcount[NJ_SAVE];
  uint8_t  meltToday, snowmanToday;
  int16_t  dayAnnounced;
  uint8_t  placeVisits[16];       // explore trips per place (family stories)
  uint8_t  shxpTaught, vortexToday, famStoryDay, lampHome;
  int16_t  nestDay; uint8_t nestFinds, pawHint;   // nest finds per day; an ancestor's favorite place
  uint8_t  placeVisits2[8];       // explore trips for places 16-23 (same save size)
  uint8_t  spare[20];             // room for future updates
};
struct SaveBlob { uint32_t magic; uint16_t ver; uint16_t size; FamData f; PetData p; };
static const uint32_t SAVE_MAGIC = 0x53473130;   // "SG10" (Version 1.0)

FamData fam;
PetData pet;
#define NPLACE 21                // places around the Watertown neighborhood (see PLACE_NAMES)
uint32_t forcedDestiny = 0;      // destiny remembers (see lockSeed)
int ktRescue = -1;               // Stab-Brake Hill: how a runaway was stopped (-1 none)

// ============================================================ RUNTIME STATE
Preferences prefs;
M5Canvas cv(&M5.Display);

// the squirrel (live copies; packed into pet on save)
float hunger = 70, happy = 70, energy = 80, cleanS = 75, health = 100;
int   stage = 0, dead = 0, isGirl = 0, nameIdx = 0, fur = 0;
float growSec = 0, ageSec = 0, noPlaySec = 0, hyperLeft = 0, hyperTroubleT = 0;
int   sickTimes = 0;
bool  sickNow = false, sickCardShown = false, buriedNut = false;
int   nuts = 0;

// settings (kept by New Game)
int  volume = 3, briIdx = 2, difficulty = 1, screenMode = 0;   // screenMode: 0 Auto 1 Wide 2 Wide flipped 3 Tall
bool sleepAlerts = true, tiltCal = false, tiltSkipped = false;
int  tiltAxis = 0, tiltSign = 1;

// world, live
int   place = 1;                 // 0 riverbank 1 paved trail 2 hardwood grove 3 pines
                                 // 4 rapids 5 Thompson Park 6 Riverwalk 7 Fort Drum edge
uint32_t sceneSeed = 1;
float sceneScroll = 0, placeTimer = 0;
int   tint = 0;                  // 0 day, 1 evening, 2 night
bool  heliNight = false;        // 12/14: only helicopters flying across the night sky are just blinking lights; pictures and games draw them whole
bool bleOn = false;              // MEET-UP Bluetooth is switched on (18f)
// LINK GAMES list (18g)
#define LK_N 5
static const char* const LK_NAME[LK_N] = {"TIC-TAC-TOE", "ACORN TAP RACE", "TWO COINS DUEL", "QUICK DRAW", "TRAIL RACE"};
static const char* const LK_DESC[LK_N] = {"Take turns, X and O", "Tap as fast as you can!", "Call the same 5 flips", "Wait for NOW!, then press", "Roll the dice, first to 16"};
static const int LK_ICON[LK_N] = {G_TTT, G_CATCH, G_COINS, G_FOX, G_RACE};

uint8_t lkMyG = 0, lkMyS = 0, lkMyN = 0; uint16_t lkMyV = 0;   // this device's link-game part of the Bluetooth hello (18g)
uint32_t visitUntil = 0; int visitFur = 0, meetCardFur = 0;   // a MEET-UP friend visiting (18f)
int   season = 0;                // 0 spring 1 summer 2 fall 3 winter
int   weather = 0;               // 0 clear 1 rain 2 fog 3 storm 4 snowing 5 rainbow
int   crowd = 1;                 // 0 quiet 1 normal 2 nice day 3 holiday
bool  snowGround = false, snowedIn = false, meltDay = false, hotDay = false;
int   ST = 30, G = 130, SB = 142;
// activity snapshot
int   snapTint = 0, snapSeason = 0, snapWeather = 0;
bool  snapSnow = false;

// mode and timing
int mode = M_SPLASH;
uint32_t modeStart = 0, modeEnd = 0, lastLoop = 0, lastFrame = 0, lastInput = 0;
uint32_t lastSaveMs = 0, tapTime = 0, lastShakeEv = 0, wobbleUntil = 0;
bool asleep = false, suppress = false, barsHidden = false, pendingGrow = false;
int  curBright = -1, alertLvl[4] = {0, 0, 0, 0};
bool dimmed = false;
bool screenDark = false;         // screen off after 1 min idle (battery)
// battery (18e_battery): warn at 25%, nap at 10%
const int LOWBATT_WARN = 25, LOWBATT_NAP = 10;
uint32_t battNextMs = 0, battPctNext = 0, vbusHighSince = 0;
int battLowReads = 0, battNapReads = 0;
bool battWarned = false, pluggedIn = false;
bool saveFailed = false;         // both save slots failed their read-back

// input events
bool evAc = false, evAh = false, evBc = false, evBh = false, evChord = false, shaken = false;
bool evTop = false, evAp = false, evBp = false;   // evAp/evBp: pressed this frame (quick games)
// Cardputer top-right button:              // Cardputer top-right button
bool evLeft = false, evRight = false, evUp = false, evDown = false;   // Cardputer arrows
char evKey = 0;                  // last typed letter (Cardputer)
float rv[3] = {0, 0, 1}, fv[3] = {0, 0, 1}, prv[3] = {0, 0, 1};
bool imuSeen = false;
uint32_t lastShake = 0;

// cards
#define CARD_Q 6
struct CardMsg { char title[28]; char body[230]; char result[40]; uint8_t type; uint8_t pic; uint8_t then; };
CardMsg cardQ[CARD_Q];
int cardN = 0, cardPage = 0, cardPages = 1;
char toastText[64] = "";
uint32_t toastUntil = 0;
char speech[40] = "";            // little speech bubble over the squirrel
uint32_t speechUntil = 0;

// hatching
int hatchTaps = 0;
bool hatchSnd = false;
bool hatchIsLegacy = false;

// activities
int actKind = 0, actVar = 0, lastVar[4] = {-1, -1, -1, -1}, actPlace = 1, lastActPlace = -1;
uint32_t actSeed = 1, actDur = 3000;
char rewardMain[24] = "";
int  rewardD[4] = {0, 0, 0, 0};  // hunger, happy, clean, energy changes for the reward box
bool actHyper = false, actDig = false, actDigOk = false, actHeli = false;
int  actHeliKind = 0, storyIdx = 0, storyNuts = 0;
float fxEat = 0;

// shake surprise
int shakeEv = 0;

// idle behavior
float sqX = 67, behX0 = 67;
int sqDir = 1, beh = 1, lastBeh[4] = {-1, -1, -1, -1};
uint32_t behStart = 0, behDur = 2000;
int  pokeCount = 0;
uint32_t pokeT = 0;

// sky and trail events on the main screen
int  skyKind = -1, skyPair = 0;  // 0 apache 1 blackhawk 2 chinook 3 falcon 4 eagle
float skyX = 0;
uint32_t skyStart = 0, nextSkyCheck = 0;
int  evKind = -1;                // trail event: see world code
uint32_t evStart = 0, evDur = 0, nextPeopleCheck = 0;
int  evOpt = 0, evOpt2 = 0;

// menu
int menuId = 0, menuSel = 0, menuPrev = 0, confirmStep = 0, confirmSel = 0, wardSel = 0;
uint32_t menuSlideT = 0;
int  menuSlideDir = 0;
int  aboutPage = 0, aboutHelmet = 0, aboutFact = 0;
uint32_t secretHoldT = 0;
char secretBuf[8] = "";
int  jPage = 0, jView = 0, jScroll = 0;
int  newSpeed = 1;               // New Game: picked game speed
char wardMsg[32] = "";

// screen direction
int  rot = -1, wideRot = 1, candRot = -1, prevMode = -1;
bool prevBars = false, turnSet = false;
uint32_t candSince = 0;
float gTall[3] = {0, 1, 0}, gWide[3] = {1, 0, 0};
int  turnStep = 0, turnRet = 0, cpRot = 1;
bool cpFlip = false;
bool tiltCalC[2] = {false, false};
int  tiltAxisC[2] = {0, 0}, tiltSignC[2] = {1, 1};

// tilt calibration
int calStep = 0, calReturn = 0, calCandAxis = -1, calCandSign = 0, calCount = 0;
int calRAxis = -1, calRSign = 0, calTries = 0, calGame = -1;
uint32_t calT = 0, calHold = 0;
float calBase[3] = {0, 0, 1}, calSum[3] = {0, 0, 0};

// games (shared)
int  gId = -1, gSize = 1, gPaid = 0, gNutsWon = 0, gLevel = 1;
bool gPaused = false, gPauseSel = false, gOver = false, gGolden = false;   // gGolden: dice 2/12 trophy skips the daily cap
uint32_t gT0 = 0, gLast = 0;
float gTiltBase = 0, gTiltSum = 0;
int  gTiltN = 0;

// sound sequencer (two voices: melody + bass)
uint16_t seqF[64], seqD[64];
int seqLen = 0, seqPos = 0;
uint32_t seqNext = 0;
bool musicOn = false;
bool musicSetting = true;          // Settings > Music (on/off), saved
int  musicId = 0, musicPos = 0;
uint32_t musicNext = 0;

// deep sleep: survives a sleep, lost when the power is cut
RTC_DATA_ATTR uint32_t rtcMagic = 0;
RTC_DATA_ATTR uint32_t rtcEpoch = 0;
bool awayChecked = false;

// ============================================================ SMALL HELPERS
uint32_t loopNow = 0;
uint32_t nowMs() { return loopNow ? loopNow : millis(); }
uint32_t since(uint32_t now, uint32_t t) { return now >= t ? now - t : 0; }
int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
int imin(int a, int b) { return a < b ? a : b; }
int imax(int a, int b) { return a > b ? a : b; }
uint32_t hsh(uint32_t a, uint32_t b) {
  uint32_t x = a * 2654435761u + b * 40503u + 12345u;
  x ^= x >> 15; x *= 2246822519u; x ^= x >> 13;
  return x;
}
uint32_t rnd(uint32_t n) { return n ? esp_random() % n : 0; }
bool chance(int pct) { return (int)rnd(100) < pct; }
// destiny: decided when the acorn appears, the same after a restart
uint32_t dr(uint32_t kind, uint32_t a) { return hsh(pet.destiny ^ (kind * 0x9E3779B9u), a); }
// the trail itself (weather, crowds): the same for the whole family
uint32_t fr(uint32_t kind, uint32_t a) { return hsh(fam.famSeed ^ (kind * 0x85EBCA6Bu), a); }
uint32_t epochNow() {
#ifdef SG_TEST
  return (uint32_t)sg_time_now();
#else
  return (uint32_t)time(nullptr);
#endif
}

float paceMul() { return fam.speed ? PACE_NORMAL : 1.0f; }
float trailDayS() { return TRAIL_DAY_S * paceMul(); }

const char* petName() { return NAMES[clampi(nameIdx, 0, NAME_COUNT - 1)]; }
const char* heShe()   { return isGirl ? "she" : "he"; }
const char* hisHer()  { return isGirl ? "her" : "his"; }
const char* himHer()  { return isGirl ? "her" : "him"; }
const char* stageName() {
  switch (stage) { case 0: return "Acorn"; case 1: return "Baby"; case 2: return "Kid"; default: return "Adult"; }
}
int ageDays()   { return (int)(ageSec / trailDayS()); }
int worldDay()  { return (int)(fam.worldSec / trailDayS()); }
int hearts()    { return health > 66 ? 3 : health > 33 ? 2 : health > 0 ? 1 : 0; }
bool isHyper()  { return hyperLeft > 0; }
bool isElder()  { return stage == 3 && ageDays() >= ELDER_DAY; }
int  oldAgeDay(){ return OLD_AGE_DAY + imax(0, 3 - sickTimes); }
// games resting for now (too much to read on a small screen); their code stays for a future version
bool retired(int g) { (void)g; return false; }        // Two Coins and One Die came back small (Dec 13)
bool knows(int g) { return !retired(g) && (TEST_ALL_GAMES || ((pet.known >> g) & 1)); }
// age tier used by games: 0 baby, 1 kid, 2 adult, 3 grey whiskers
int ageTier() { return stage <= 1 ? 0 : stage == 2 ? 1 : isElder() ? 3 : 2; }

uint16_t mix565(uint16_t a, uint16_t b, int t) {     // t: 0..16 of b
  int ar = (a >> 11) & 31, ag = (a >> 5) & 63, ab = a & 31;
  int br = (b >> 11) & 31, bg = (b >> 5) & 63, bb = b & 31;
  int r = ar + (br - ar) * t / 16, g = ag + (bg - ag) * t / 16, bl = ab + (bb - ab) * t / 16;
  return (uint16_t)((r << 11) | (g << 5) | bl);
}
// tint scenery for time of day and weather
uint16_t T(uint16_t c) {
  if (tint == 1) c = mix565(c, rgb(255, 140, 70), 4);
  else if (tint == 2) c = mix565(c, rgb(8, 12, 45), 10);
  if (weather == 1 || weather == 3) c = mix565(c, rgb(90, 100, 120), 4);
  else if (weather == 2) c = mix565(c, rgb(200, 205, 210), 5);
  return c;
}

int moodLevel() {
  if (stage == 0) return 1;
  if (sickNow) return 2;
  float avg = (hunger + happy + energy + cleanS) / 4;
  return avg > 60 ? 0 : avg > 30 ? 1 : 2;
}
// The Funzzies spirit test: the "-ies" words only when the squirrel is happy.
bool funzzy() { return stage >= 1 && moodLevel() == 0 && !sickNow; }
const char* W_OOPS()  { return funzzy() ? "Ooopsies!" : "Oops!"; }
const char* W_WHOA()  { return funzzy() ? "Whooopsies!" : "Whoa!"; }
const char* W_WEE()   { return funzzy() ? "Weeeeooo!" : "Wee!"; }
const char* W_FUN()   { return funzzy() ? "Funzzies!" : "Nice!"; }

// ============================================================ TEXT
bool wrapDry = false;     // true = measure only, draw nothing
int lineH(int size) { return 9 * size + (size == 1 ? 2 : 1); }
int drawWrap(const char* s, int cx, int y, int size, uint16_t col, int maxW) {
  cv.setTextSize(size);
  cv.setTextColor(col);
  int maxChars = imax(1, maxW / (6 * size));
  char line[64];
  int len = 0;
  const char* p = s;
  while (true) {
    char word[64];
    int wl = 0;
    while (*p && *p != ' ' && *p != '\n' && wl < 62) word[wl++] = *p++;
    word[wl] = 0;
    if (len > 0 && len + 1 + wl > maxChars) {
      line[len] = 0;
      cv.setCursor(cx - len * 3 * size, y);
      if (!wrapDry) cv.print(line);
      y += lineH(size);
      len = 0;
    }
    if (wl > 0) {
      if (len > 0) line[len++] = ' ';
      for (int i = 0; i < wl && len < 62; i++) line[len++] = word[i];
    }
    if (*p == '\n' || *p == 0) {
      if (len > 0) {
        line[len] = 0;
        cv.setCursor(cx - len * 3 * size, y);
        if (!wrapDry) cv.print(line);
        y += lineH(size);
        len = 0;
      } else if (*p == '\n') y += 4;
      if (*p == 0) break;
      p++;
    } else if (*p == ' ') p++;
  }
  return y;
}
// left-aligned wrap (cards)
int drawWrapL(const char* s, int x, int y, int size, uint16_t col, int maxW) {
  cv.setTextSize(size);
  cv.setTextColor(col);
  int maxChars = imax(1, maxW / (6 * size));
  char line[64];
  int len = 0;
  const char* p = s;
  while (true) {
    char word[64];
    int wl = 0;
    while (*p && *p != ' ' && *p != '\n' && wl < 62) word[wl++] = *p++;
    word[wl] = 0;
    if (len > 0 && len + 1 + wl > maxChars) {
      line[len] = 0; cv.setCursor(x, y); if (!wrapDry) cv.print(line); y += lineH(size); len = 0;
    }
    if (wl > 0) { if (len > 0) line[len++] = ' '; for (int i = 0; i < wl && len < 62; i++) line[len++] = word[i]; }
    if (*p == '\n' || *p == 0) {
      if (len > 0) { line[len] = 0; cv.setCursor(x, y); if (!wrapDry) cv.print(line); y += lineH(size); len = 0; }
      else if (*p == '\n') y += 4;
      if (*p == 0) break;
      p++;
    } else if (*p == ' ') p++;
  }
  return y;
}
bool longestWordFits(const char* s, int size, int maxW) {
  int maxChars = maxW / (6 * size), wl = 0;
  for (const char* p = s; ; p++) {
    if (*p == ' ' || *p == '\n' || *p == 0) { if (wl > maxChars) return false; wl = 0; if (!*p) break; }
    else wl++;
  }
  return true;
}
int wrapHeight(const char* s, int size, int maxW) {
  wrapDry = true;
  int end = drawWrapL(s, 0, 0, size, TFT_WHITE, maxW);
  wrapDry = false;
  return end;
}
bool wrapFits(const char* s, int size, int maxW, int top, int bottom) {
  if (!longestWordFits(s, size, maxW)) return false;
  return top + wrapHeight(s, size, maxW) <= bottom;
}
int drawTitle(const char* s, int y, uint16_t col) {
  int size = longestWordFits(s, 2, SCR_W - 8) ? 2 : 1;
  return drawWrap(s, SCR_W / 2, y, size, col, SCR_W - 8);
}
void textAt(const char* s, int x, int y, int size, uint16_t col) {
  cv.setTextSize(size); cv.setTextColor(col); cv.setCursor(x, y); cv.print(s);
}
void textC(const char* s, int y, int size, uint16_t col) {
  textAt(s, (SCR_W - (int)strlen(s) * 6 * size) / 2, y, size, col);
}
void textCX(const char* s, int cx, int y, int size, uint16_t col) {
  textAt(s, cx - (int)strlen(s) * 3 * size, y, size, col);
}
void textR(const char* s, int rx, int y, int size, uint16_t col) {
  textAt(s, rx - (int)strlen(s) * 6 * size, y, size, col);
}

// Fill in a line: $ = name, ^ = he/she, ~ = his/her, @ = him/her
void fillText(const char* src, char* out, int cap) {
  int n = 0;
  bool startOfSentence = true;
  for (const char* p = src; *p && n < cap - 1; p++) {
    const char* ins = nullptr;
    if (*p == '$') ins = petName();
    else if (*p == '^') ins = heShe();
    else if (*p == '~') ins = hisHer();
    else if (*p == '@') ins = himHer();
    if (ins) {
      for (int i = 0; ins[i] && n < cap - 1; i++) {
        char c = ins[i];
        if (i == 0 && startOfSentence && c >= 'a' && c <= 'z') c -= 32;
        out[n++] = c;
      }
      startOfSentence = false;
    } else {
      out[n++] = *p;
      if (*p == '.' || *p == '!' || *p == '?') startOfSentence = true;
      else if (*p != ' ' && *p != '"') startOfSentence = false;
    }
  }
  out[n] = 0;
}

// ============================================================ SOUND
// Sound effects: flat lists of frequency, milliseconds. 0 = rest.
const uint16_t J_CLICK[]   = {900, 30};
const uint16_t J_PICK[]    = {1200, 40};
const uint16_t J_NO[]      = {300, 90};
const uint16_t J_TAP[]     = {650, 60, 500, 60};
const uint16_t J_FEED[]    = {800, 60, 1000, 60};
const uint16_t J_CLEAN[]   = {1200, 50, 1400, 50};
const uint16_t J_REST[]    = {500, 120, 400, 160};
const uint16_t J_REWARD[]  = {900, 60, 1200, 60, 1600, 100};
const uint16_t J_CHATTER[] = {2600, 35, 0, 25, 2300, 35, 0, 25, 2600, 35, 0, 25, 2000, 60};
const uint16_t J_CHUK[]    = {2200, 40, 0, 60, 2200, 40};
const uint16_t J_ACHOO[]   = {1400, 40, 1700, 40, 600, 120};
const uint16_t J_SQUEAK[]  = {2400, 30, 2900, 40};
const uint16_t J_HATCH[]   = {523, 110, 659, 110, 784, 110, 1047, 160, 0, 60, 784, 100, 1047, 260};
const uint16_t J_GROW[]    = {659, 110, 784, 110, 988, 110, 1319, 180, 0, 50, 988, 100, 1319, 100, 1568, 280};
const uint16_t J_EXPLORE[] = {587, 100, 740, 100, 880, 100, 740, 100, 880, 100, 1175, 180, 0, 40, 880, 90, 1175, 220};
const uint16_t J_WIN[]     = {784, 90, 988, 90, 1175, 90, 1568, 220};
const uint16_t J_GOLD[]    = {1047, 80, 1319, 80, 1568, 80, 2093, 240};
const uint16_t J_LEGEND[]  = {784, 100, 988, 100, 1175, 100, 1568, 140, 0, 50, 1319, 100, 1568, 100, 2093, 300};
const uint16_t J_WHUP[]    = {110, 70, 0, 90, 110, 70, 0, 90, 110, 70, 0, 90, 110, 70};
const uint16_t J_SPLASH[]  = {500, 40, 300, 60, 200, 80};
const uint16_t J_BELL[]    = {2600, 60, 0, 40, 2600, 60};

bool soundOn() { return volume > 0; }
// 12/14 "slightly better" sound effects (his pick): the same notes and lengths, played with a warmer
// rounded wave (as loud as the old square), little slides between close notes, a tiny wobble on long
// notes, a soft echo at the end of longer sounds, a real noise splash and a ringing bike bell.
uint8_t seqV[64];                                        // per-step channel volume (the echo is quieter)
uint8_t SFX_WAVE[32];
bool sfxWaveReady = false;
void sfxBuildWave() {                                    // a soft square: round corners, full height (so it isn't quieter)
  for (int i = 0; i < 32; i++) {
    float sv = sinf(i * 6.2832f / 32);
    float v = tanhf(2.4f * sv) / tanhf(2.4f);
    SFX_WAVE[i] = (uint8_t)clampi(128 + (int)(v * 127), 0, 255);
  }
  sfxWaveReady = true;
}
void seqPush(uint16_t f, uint16_t d, uint8_t v) { if (seqLen < 64) { seqF[seqLen] = f; seqD[seqLen] = d; seqV[seqLen] = v; seqLen++; } }
void playNotes(const uint16_t* data, int count, bool append) {
  if (!soundOn()) return;
  if (!append || seqPos >= seqLen) { seqLen = 0; seqPos = 0; seqNext = 0; }
  int notes = 0; uint16_t prev = 0, lastF = 0, lastD = 0;
  for (int i = 0; i + 1 < count; i += 2) {
    uint16_t f = data[i], d = data[i + 1];
    if (f && prev && d >= 40 && abs((int)f - (int)prev) * 10 < (int)f * 6) {     // slide in from the last note
      seqPush((uint16_t)((f + prev) / 2), 12, 255); d -= 12;
    }
    if (f && d >= 150) { uint16_t a = d / 3; seqPush(f, a, 255); seqPush((uint16_t)(f * 1.012f), a, 255); seqPush(f, d - 2 * a, 255); }   // a tiny wobble
    else seqPush(f, d, 255);
    if (f) { notes++; lastF = f; lastD = d; }
    prev = f;
  }
  bool bell = (data == J_BELL);
  if ((notes >= 4 || bell) && lastF) {                   // a soft echo of the last note
    seqPush(0, 30, 255);
    seqPush(lastF, (uint16_t)imax(40, lastD * 4 / 5), bell ? 110 : 80);
    if (bell) seqPush(lastF, 90, 45);                    // the bell keeps ringing
  }
  if (data == J_SPLASH) sfxSplash();
}
void sfxSplash() {                                       // a short burst of noise that fades (water!)
  static uint8_t nz[2400]; static bool made = false;
  if (!made) {
    uint32_t r = 12345;
    for (int i = 0; i < 2400; i++) {
      r = r * 1103515245u + 12345u;
      float env = 1.0f - i / 2400.0f; env *= env;
      int n = (int)((r >> 16) & 255) - 128;
      static int lp = 0; lp = (lp * 3 + n) / 4;        // a little softer than plain hiss
      nz[i] = (uint8_t)clampi(128 + (int)(lp * 1.6f * env), 0, 255);
    }
    made = true;
  }
  M5.Speaker.setChannelVolume(3, 200);
  M5.Speaker.playRaw(nz, sizeof(nz), 16000, false, 1, 3, true);
}
#define PLAY(j)   playNotes(j, (int)(sizeof(j) / sizeof(j[0])), false)
#define PLAYQ(j)  playNotes(j, (int)(sizeof(j) / sizeof(j[0])), true)
void beep(int freq, int dur) { uint16_t one[2] = {(uint16_t)freq, (uint16_t)dur}; playNotes(one, 2, false); }
void alertBeeps(int n) {
  if (!soundOn()) return;
  seqLen = 0; seqPos = 0; seqNext = 0;
  for (int i = 0; i < n && seqLen < 40; i++) { seqPush(1800, 90, 255); seqPush(0, 90, 255); }
  PLAYQ(J_CHATTER);
}
void applyVolume() { M5.Speaker.setVolume(VOL_VAL[clampi(volume, 0, 5)]); }

// ---- music: the Squirrelgotchi theme (chiptune, melody + bass), and a soft goodbye tune
// MIDI note, length in sixteenths. 0 = rest.
const uint8_t TH_MEL[] = {
  76,2, 79,2, 81,2, 79,2, 76,4, 72,4,      74,2, 76,2, 77,2, 76,2, 74,8,
  76,2, 79,2, 81,2, 84,2, 83,4, 79,4,      81,2, 79,2, 76,2, 74,2, 72,8,
  77,4, 81,2, 77,2, 76,4, 79,4,            74,2, 76,2, 77,2, 81,2, 79,8,
  84,2, 83,2, 81,2, 79,2, 77,2, 76,2, 74,2, 76,2,   72,4, 67,4, 72,8,
  79,2, 0,2, 79,2, 81,2, 79,2, 76,2, 79,4, 77,2, 0,2, 77,2, 79,2, 77,2, 74,2, 77,4,
  76,2, 0,2, 76,2, 77,2, 79,2, 81,2, 83,2, 84,2,   86,4, 84,4, 79,8,
};
const uint8_t TH_BASS[] = {
  48,4, 55,4, 48,4, 55,4,   43,4, 50,4, 43,4, 50,4,   45,4, 52,4, 45,4, 52,4,   48,4, 55,4, 48,4, 55,4,
  41,4, 48,4, 41,4, 48,4,   43,4, 50,4, 43,4, 50,4,   41,4, 48,4, 43,4, 50,4,   48,4, 43,4, 48,8,
  48,4, 55,4, 48,4, 55,4,   43,4, 50,4, 43,4, 50,4,   45,4, 52,4, 41,4, 48,4,   43,4, 47,4, 43,8,
};
const uint8_t BYE_MEL[] = {
  64,4, 67,4, 69,4, 67,4, 64,8, 60,8,   62,4, 64,4, 65,4, 64,4, 62,16,
  64,4, 67,4, 69,4, 72,4, 71,8, 67,8,   69,4, 67,4, 64,4, 62,4, 60,24,
};
const uint8_t BYE_BASS[] = {
  48,16, 48,16,   43,16, 43,16,   45,16, 45,16,   41,16, 43,8, 36,24,
};
int melPos = 0, bassPos = 0;
uint32_t musicHoldUntil = 0;             // the boot sound plays first
uint32_t melNext = 0, bassNext = 0;
float midiHz(int n) { return 440.0f * powf(2.0f, (n - 69) / 12.0f); }
void startMusic(int id) {                // 1 theme (loops), 2 goodbye (once)
  musicOn = soundOn() && musicSetting; musicId = id; melPos = 0; bassPos = 0; melNext = 0; bassNext = 0;
  M5.Speaker.setChannelVolume(1, MUSIC_MEL_VOL); M5.Speaker.setChannelVolume(2, MUSIC_BASS_VOL);   // music sits well under the sound effects
}
void stopMusic() { musicOn = false; M5.Speaker.stop(1); M5.Speaker.stop(2); }
void musicTick(uint32_t now) {
  if (!musicOn || !soundOn() || !musicSetting) return;
  if (musicHoldUntil) { if ((int32_t)(now - musicHoldUntil) < 0) return; musicHoldUntil = 0; melNext = 0; }
  const uint8_t* mel = musicId == 1 ? TH_MEL : BYE_MEL;
  const uint8_t* bas = musicId == 1 ? TH_BASS : BYE_BASS;
  int mlen = musicId == 1 ? (int)sizeof(TH_MEL) : (int)sizeof(BYE_MEL);
  int blen = musicId == 1 ? (int)sizeof(TH_BASS) : (int)sizeof(BYE_BASS);
  int step = musicId == 1 ? 105 : 150;     // ms per sixteenth
  if (melNext == 0) { melNext = now; bassNext = now; }
  if (now >= melNext) {
    if (melPos >= mlen) { if (musicId == 1) melPos = 0; else { musicOn = false; return; } }
    int n = mel[melPos], d = mel[melPos + 1] * step;
    if (n) M5.Speaker.tone(midiHz(n), d - 12, 1, true);
    melNext = now + d; melPos += 2;
  }
  if (now >= bassNext) {
    if (bassPos >= blen) { if (musicId == 1) bassPos = 0; else bassPos = blen; }
    if (bassPos < blen) {
      int n = bas[bassPos], d = bas[bassPos + 1] * step;
      if (n) M5.Speaker.tone(midiHz(n), d * 3 / 4, 2, true);
      bassNext = now + d; bassPos += 2;
    } else bassNext = now + 1000000;
  }
}
void soundTick(uint32_t now) {
  if (seqPos < seqLen && now >= seqNext) {
    if (seqF[seqPos] > 0) {
      if (!sfxWaveReady) sfxBuildWave();
      M5.Speaker.setChannelVolume(0, seqV[seqPos]);       // full for the notes (the master volume still applies), softer for the echo
      M5.Speaker.tone(seqF[seqPos], imax(80, seqD[seqPos]), 0, true, SFX_WAVE, sizeof(SFX_WAVE));   // very short blips don't sound on the StickS3 speaker
    }
    seqNext = now + seqD[seqPos] + 6;
    seqPos++;
  }
  musicTick(now);
}

// ============================================================ SAVE / LOAD
void queueCard(const char* title, const char* body, const char* result, int type, int pic);   // (declared early: saveGame uses it)
// Settings live in their own place, so New Game keeps them.
void saveSettings() {
  prefs.begin("sqg3s", false);
  prefs.putInt("vol", volume);     prefs.putInt("bri", briIdx);
  prefs.putInt("dif", difficulty); prefs.putBool("sal", sleepAlerts);
  prefs.putInt("scr", screenMode); prefs.putBool("turn", turnSet);  prefs.putInt("wrot", wideRot);
  prefs.putFloat("gt0", gTall[0]); prefs.putFloat("gt1", gTall[1]); prefs.putFloat("gt2", gTall[2]);
  prefs.putFloat("gw0", gWide[0]); prefs.putFloat("gw1", gWide[1]); prefs.putFloat("gw2", gWide[2]);
  prefs.putBool("tcT", tiltCalC[0]); prefs.putInt("taT", tiltAxisC[0]); prefs.putInt("tsT", tiltSignC[0]);
  prefs.putBool("tcW", tiltCalC[1]); prefs.putInt("taW", tiltAxisC[1]); prefs.putInt("tsW", tiltSignC[1]);
  prefs.putBool("cpf", cpFlip); prefs.putBool("mus", musicSetting);
  prefs.end();
}
void loadSettings() {
  prefs.begin("sqg3s", false);
  volume = clampi(prefs.getInt("vol", 3), 0, 5);
  briIdx = clampi(prefs.getInt("bri", 2), 1, 4);
  difficulty = clampi(prefs.getInt("dif", 1), 0, 2);
  sleepAlerts = prefs.getBool("sal", true);
  screenMode = clampi(prefs.getInt("scr", 0), 0, 3);
  turnSet = prefs.getBool("turn", false);
  wideRot = (prefs.getInt("wrot", 1) == 3) ? 3 : 1;
  gTall[0] = prefs.getFloat("gt0", 0); gTall[1] = prefs.getFloat("gt1", 1); gTall[2] = prefs.getFloat("gt2", 0);
  gWide[0] = prefs.getFloat("gw0", 1); gWide[1] = prefs.getFloat("gw1", 0); gWide[2] = prefs.getFloat("gw2", 0);
  tiltCalC[0] = prefs.getBool("tcT", false); tiltAxisC[0] = clampi(prefs.getInt("taT", 0), 0, 2); tiltSignC[0] = prefs.getInt("tsT", 1) < 0 ? -1 : 1;
  tiltCalC[1] = prefs.getBool("tcW", false); tiltAxisC[1] = clampi(prefs.getInt("taW", 0), 0, 2); tiltSignC[1] = prefs.getInt("tsW", 1) < 0 ? -1 : 1;
  cpFlip = prefs.getBool("cpf", false);
  musicSetting = prefs.getBool("mus", true);
  prefs.end();
}

void packPet() {
  pet.hunger = hunger; pet.happy = happy; pet.energy = energy; pet.cleanS = cleanS; pet.health = health;
  pet.growSec = growSec; pet.ageSec = ageSec; pet.noPlaySec = noPlaySec; pet.hyperLeft = hyperLeft;
  pet.stage = stage; pet.dead = dead; pet.isGirl = isGirl; pet.fur = fur; pet.sickTimes = sickTimes;
  pet.nameId = nameIdx; pet.buriedNut = buriedNut;
  fam.nuts = nuts; fam.place = place; fam.sceneSeed = sceneSeed;
}
void unpackPet() {
  hunger = pet.hunger; happy = pet.happy; energy = pet.energy; cleanS = pet.cleanS; health = pet.health;
  growSec = pet.growSec; ageSec = pet.ageSec; noPlaySec = pet.noPlaySec; hyperLeft = pet.hyperLeft;
  stage = clampi(pet.stage, 0, 3); dead = clampi(pet.dead, 0, 4); isGirl = pet.isGirl ? 1 : 0;
  fur = clampi(pet.fur, 0, 2); sickTimes = pet.sickTimes; nameIdx = clampi(pet.nameId, 0, NAME_COUNT - 1);
  buriedNut = pet.buriedNut; nuts = imax(0, fam.nuts); place = clampi(fam.place, 0, NPLACE - 1); sceneSeed = fam.sceneSeed;
  sickNow = health <= 33 && health > 0;
}
// Every save is read back and compared (Field Test 12/13: the save area can fail silently when full).
bool writeBlob(const char* key) {
  SaveBlob* b = new SaveBlob;
  SaveBlob* r = new SaveBlob;
  memset(b, 0, sizeof(SaveBlob));
  b->magic = SAVE_MAGIC; b->ver = 3; b->size = sizeof(SaveBlob);
  b->f = fam; b->p = pet;
  size_t w = prefs.putBytes(key, b, sizeof(SaveBlob));
  bool ok = (w == sizeof(SaveBlob)) && prefs.getBytesLength(key) == sizeof(SaveBlob) &&
            prefs.getBytes(key, r, sizeof(SaveBlob)) == sizeof(SaveBlob) && memcmp(b, r, sizeof(SaveBlob)) == 0;
  delete b; delete r;
  return ok;
}
bool readBlob(const char* key) {
  if (prefs.getBytesLength(key) != sizeof(SaveBlob)) return false;
  SaveBlob* b = new SaveBlob;
  prefs.getBytes(key, b, sizeof(SaveBlob));
  bool ok = (b->magic == SAVE_MAGIC && b->size == sizeof(SaveBlob));
  if (ok) { fam = b->f; pet = b->p; }
  delete b;
  return ok;
}
// Two save slots, written one after the other: if the power dies in the middle of one, the other is whole.
void saveGame() {
  packPet();
  prefs.begin("sqg3", false);
  bool ok1 = writeBlob("g");
  bool ok2 = writeBlob("g2");
  prefs.end();
  lastSaveMs = nowMs();
  bool failNow = !ok1 && !ok2;
  if (failNow && !saveFailed) { saveFailed = true; queueCard("SAVE FAILED", "The game couldn't save. Turn it off and on again. If this keeps happening, tell Squirrel Hunter XP!", "", 3, 0); }
  if (!failNow) saveFailed = false;
}
bool loadGame() {
  prefs.begin("sqg3", false);
  bool ok = readBlob("g");
  if (!ok) ok = readBlob("g2");                          // the backup slot
  prefs.end();
  if (ok) unpackPet();
  return ok;
}
// The checkpoint: saved the moment an acorn appears. The secret restart loads it.
void saveCheckpoint() {
  packPet();
  prefs.begin("sqg3", false);
  if (!writeBlob("cp")) writeBlob("cp");
  prefs.end();
}
bool loadCheckpoint() {
  prefs.begin("sqg3", false);
  bool ok = readBlob("cp");
  prefs.end();
  if (ok) unpackPet();
  return ok;
}
void eraseEverything() {                 // hidden factory reset
  prefs.begin("sqg3", false); prefs.clear(); prefs.end();
  prefs.begin("sqg3s", false); prefs.clear(); prefs.end();
}

// ============================================================ JOURNAL HELPERS
void toast(const char* s);
void queueCard(const char* title, const char* body, const char* result, int type, int pic);
bool jAdd(int id) {                      // returns true the first time the family sees it
  if (id < 0 || id >= NJ) return false;
  bool first = fam.jcount[id] == 0;
  if (fam.jcount[id] < 65000) fam.jcount[id]++;
  if (pet.jcount[id] < 65000) pet.jcount[id]++;
  if (first) {
    fam.jfirstGen[id] = (uint8_t)imin(fam.generation, 255);
    char b[60];
    snprintf(b, sizeof(b), "New in the Journal: %s", JOURNAL[id].name);
    toast(b);
  }
  // Trail Legend badge: every legendary seen
  if (fam.jcount[J_GIANT] && fam.jcount[J_BUCK] && fam.jcount[J_BOTH]) fam.badges |= 1;
  saveGame();                            // saved the moment it happens
  return first;
}
bool explained(int ex) { return (fam.explained >> ex) & 1; }
void explainOnce(int ex) {
  if (explained(ex)) return;
  fam.explained |= (1 << ex);
  queueCard(EX_TITLE[ex], EX_TEXT[ex], "", 5, 0);
  saveGame();
}

// ============================================================ FAMILY / ACORN
void rollIdentity(bool legacy, int parentFur) {
  isGirl = (int)(dr(1, 0) % 2);
  // fur: a legacy baby has a good chance of the parent's fur
  if (legacy && parentFur >= 0 && dr(2, 0) % 100 < 45) fur = parentFur; else fur = (int)(dr(2, 1) % 3);
  // name: rare honor name for Chestnut, else a nut name not on the family tree
  if (dr(3, 0) % 25 == 0) { nameIdx = isGirl ? NAME_CHESSIE : NAME_CHET; return; }
  int pool[13], n = 0;
  int a0 = isGirl ? NAME_GIRL0 : NAME_BOY0, an = isGirl ? NAME_GIRLN : NAME_BOYN;
  for (int pass = 0; pass < 2 && n == 0; pass++) {
    for (int i = 0; i < an; i++) if (pass || !((fam.namesUsed >> (a0 + i)) & 1)) pool[n++] = a0 + i;
    for (int i = 0; i < NAME_ANYN; i++) if (pass || !((fam.namesUsed >> (NAME_ANY0 + i)) & 1)) pool[n++] = NAME_ANY0 + i;
    if (n == 0) fam.namesUsed = 0;
  }
  nameIdx = pool[dr(3, 1) % n];
}
bool isBabyGame(int g) { return g >= 0 && g < NG && GAMES[g].minStage == 1 && !retired(g); }
int  favoriteGame() {                    // most played (for the next generation)
  int best = -1, bp = 0;
  for (int g = 0; g < NG; g++) if (pet.plays[g] > bp) { bp = pet.plays[g]; best = g; }
  return best;
}
void newAcorn(bool legacy, int inheritNuts, int parentFur, int parentFav) {
  memset(&pet, 0, sizeof(pet));
  pet.destiny = forcedDestiny ? forcedDestiny : (esp_random() ^ (uint32_t)millis() * 2654435761u);
  forcedDestiny = 0;
  pet.pawHint = 255;
  pet.teachLater = -1;
  pet.capDay = -1; pet.buyDay = -1; pet.dayAnnounced = -1;
  hunger = 70; happy = 70; energy = 80; cleanS = 75; health = 100;
  stage = 0; dead = 0; growSec = 0; ageSec = 0; noPlaySec = 0; hyperLeft = 0;
  sickTimes = 0; sickNow = false; sickCardShown = false; buriedNut = false;
  hatchTaps = 0; hatchIsLegacy = legacy;
  for (int i = 0; i < 4; i++) alertLvl[i] = 0;
  rollIdentity(legacy, parentFur);
  // exactly one game at hatching
  int first;
  if (legacy && isBabyGame(parentFav)) first = parentFav;
  else {
    int babies[NG], n = 0;
    for (int g = 0; g < NG; g++) if (isBabyGame(g)) babies[n++] = g;
    first = babies[dr(4, 0) % n];
    if (legacy && parentFav >= 0) pet.teachLater = parentFav;   // big cousin teaches it later
  }
  pet.known = (1u << first);
  nuts = legacy ? inheritNuts : 0;
  saveGame();
  saveCheckpoint();
}
void newFamily(int speed) {
  memset(&fam, 0, sizeof(fam));
  fam.speed = speed ? 1 : 0;
  fam.generation = 1;
  int ticket = takeNewGameTicket();       // destiny remembers (see lockSeed)
  fam.famSeed = lockSeed(1, ticket);
  fam.worldSec = 0;                      // first morning of spring
  fam.place = 1;
  fam.sceneSeed = lockSeed(3, ticket);
  forcedDestiny = lockSeed(2, ticket);
  place = 1; sceneSeed = fam.sceneSeed; sceneScroll = 0;
  newAcorn(false, 0, -1, -1);
}
void recordToTree() {                    // the squirrel joins the family tree
  if (fam.treeN >= TREE_MAX) {           // keep the newest
    memmove(&fam.tree[0], &fam.tree[1], sizeof(TreeEntry) * (TREE_MAX - 1));
    fam.treeN = TREE_MAX - 1;
  }
  TreeEntry& e = fam.tree[fam.treeN++];
  e.name = nameIdx; e.girl = isGirl; e.fur = fur; e.cause = dead; e.age = (uint8_t)imin(ageDays(), 255);
  e.gen = fam.generation;
  e.hl = 255;                            // highlight: the rarest thing it saw
  static const int tHL[] = {J_BOTH, J_GIANT, J_BUCK, J_DICEGOLD, J_GOLDACORN, J_CHINOOK, J_SHXP, J_HOLE, J_EDGECOIN};
  for (unsigned i = 0; i < sizeof(tHL) / sizeof(tHL[0]); i++) if (pet.jcount[tHL[i]]) { e.hl = tHL[i]; break; }
  fam.namesUsed |= (1u << nameIdx);
  // for family stories: favorite place, favorite game and its best score
  int fp = -1, fv = 0;
  for (int i = 0; i < NPLACE; i++) if (placeVisitN(i) > fv) { fv = placeVisitN(i); fp = i; }
  e.favPlace = fp < 0 ? 255 : fp;
  int fg = favoriteGame();
  e.favGame = fg < 0 ? 255 : fg;
  e.favBest = 0;
  if (fg >= 0) for (int d = 0; d < 3; d++) if (fam.best[fg][d] > e.favBest) e.favBest = fam.best[fg][d];
}

// ============================================================ SCREEN DIRECTION
// "Turn" = the screen rotating. "Tilt" = steering in games. Never swapped.
template<typename T, typename = void> struct AdvBoard { static int v() { return -999; } };
template<typename T> struct AdvBoard<T, decltype((void)T::board_M5CardputerADV)> { static int v() { return (int)T::board_M5CardputerADV; } };
bool detectCardputer() {
#ifdef FOR_CARDPUTER
  return true;
#endif
  int b = (int)M5.getBoard();
  return b == (int)m5::board_t::board_M5Cardputer || b == AdvBoard<m5::board_t>::v();
}
void findCardputerRotation() {
  static const int tTRY[4] = {1, 3, 0, 2};
  for (int i = 0; i < 4; i++) {
    M5.Display.setRotation(tTRY[i]);
    if (M5.Display.width() > M5.Display.height()) { cpRot = tTRY[i]; break; }
  }
}
int cpRotation() { return (cpRot + (cpFlip ? 2 : 0)) & 3; }
bool isWideScreen() { return SCR_W > SCR_H; }
int  wideFlipRot()  { return (wideRot + 2) & 3; }
int  rotFlip()      { if (IS_CARDPUTER) return 1; return (rot == 2 || rot == wideFlipRot()) ? -1 : 1; }
void syncTilt() {
  int c = isWideScreen() ? 1 : 0;
  tiltCal = tiltCalC[c];
  tiltAxis = tiltAxisC[c];
  tiltSign = tiltSignC[c] * rotFlip();
}
void applyRotation(int r) {
  r &= 3;
  if (r == rot && cv.width() == M5.Display.width()) return;
  rot = r;
  M5.Display.setRotation(rot);
  SCR_W = M5.Display.width();
  SCR_H = M5.Display.height();
  SCW = SCR_W;
  cv.deleteSprite();
  cv.setColorDepth(16);
  cv.createSprite(SCR_W, SCR_H);
  cv.setFont(&fonts::Font0);
  cv.setTextWrap(false);
  syncTilt();
  lastFrame = 0;
}
void unitVec(float* out) {
  float n = sqrtf(fv[0] * fv[0] + fv[1] * fv[1] + fv[2] * fv[2]);
  if (n < 0.3f) n = 1;
  for (int i = 0; i < 3; i++) out[i] = fv[i] / n;
}
int physicalRot() {                      // which way up is it held? -1 = can't tell
  if (IS_CARDPUTER || !turnSet || !imuSeen) return -1;
  float g[3];
  unitVec(g);
  float dt = g[0] * gTall[0] + g[1] * gTall[1] + g[2] * gTall[2];
  float dw = g[0] * gWide[0] + g[1] * gWide[1] + g[2] * gWide[2];
  float best = 0.75f;
  int r = -1;
  if (dt > best)  { best = dt;  r = 0; }
  if (-dt > best) { best = -dt; r = 2; }
  if (dw > best)  { best = dw;  r = wideRot; }
  if (-dw > best) { r = wideFlipRot(); }
  return r;
}
// The locked Screen settings are set by the device itself (not Turn setup).
const int ROT_WIDE = 1, ROT_WIDEFLIP = 3, ROT_TALL = 0;
int lockedRot() { return screenMode == 1 ? ROT_WIDE : screenMode == 2 ? ROT_WIDEFLIP : ROT_TALL; }
int wideFacing() {                       // Auto: wide, whichever way it is held
  if (IS_CARDPUTER) return cpRotation();
  if (screenMode != 0) return lockedRot();
  int ph = physicalRot();
  if (ph == 1 || ph == 3) return ph;
  return (rot == 1 || rot == 3) ? rot : ROT_WIDE;
}
int freeRot() {                          // the way the player holds it (or the locked setting)
  if (IS_CARDPUTER) return cpRotation();
  if (screenMode != 0) return lockedRot();
  int ph = physicalRot();
  return (ph >= 0) ? ph : (rot < 0 ? ROT_WIDE : rot);
}
bool menuFamily(int m) {
  return m == M_MENU || m == M_STATUS || m == M_ABOUT || m == M_CONFIRM || m == M_WARD || m == M_SPLASH ||
         m == M_JOURNAL || m == M_SECRET || m == M_WIPE || m == M_ROLL;
}
bool lockedMode(int m) {
  return m == M_ACT || m == M_HATCH || m == M_CARD || m == M_SHAKEEV || m == M_GAME || m == M_CALIB || m == M_TURN || m == M_LINK;
}
int desiredRot() {
  if (IS_CARDPUTER) return cpRotation();
  if (mode == M_GAME && gId == G_DASH && screenMode == 3) return ROT_WIDE;     // Dash always plays wide
  if (screenMode != 0) return lockedRot();         // locked: everything that way, nothing turns
  if (menuFamily(mode)) return wideFacing();
  if (lockedMode(mode)) return rot < 0 ? ROT_WIDE : rot;
  if (mode == M_MAIN && barsHidden && stage >= 1) return ROT_WIDE;   // idle: regular wide
  return freeRot();
}
void updateRotation(uint32_t now) {
  int want = desiredRot();
  bool instant = (mode != prevMode) || (barsHidden != prevBars);
  if (want != rot) {
    if (instant || !(mode == M_MAIN || mode == M_DEAD)) { applyRotation(want); candRot = -1; }
    else if (candRot != want) { candRot = want; candSince = now; }
    else if (since(now, candSince) >= 1000) { applyRotation(want); candRot = -1; }
  } else candRot = -1;
  prevMode = mode;
  prevBars = barsHidden;
}
void enterPlayRotation() {
  if (IS_CARDPUTER) { applyRotation(cpRotation()); return; }
  if (gId == G_DASH && mode == M_GAME) { applyRotation(screenMode == 2 ? ROT_WIDEFLIP : screenMode == 0 ? wideFacing() : ROT_WIDE); return; }
  applyRotation(screenMode != 0 ? lockedRot() : freeRot());
}

// ---------------------------------------------------------------- Turn setup (StickS3)
void goMain();
void openMenu(int id);
void startTurn(int ret) {
  turnRet = ret; turnStep = 0;
  mode = M_TURN; modeStart = nowMs();
  applyRotation(0);
}
void finishTurn() {
  saveSettings();
  if (turnRet == 1) { if (dead) { mode = M_DEAD; modeStart = nowMs(); } else goMain(); }
  else openMenu(2);
}
void updateTurn(uint32_t now) {
  if (evChord || evTop) { finishTurn(); return; }
  if (turnStep == 0) {
    if (evAc || evAh) { unitVec(gTall); turnStep = 1; applyRotation(wideRot); PLAY(J_PICK); }
  } else if (turnStep == 1) {
    if (evBc || evBh) { applyRotation((rot + 2) & 3); PLAY(J_CLICK); }
    if (evAc || evAh) {
      float g[3];
      unitVec(g);
      float d = g[0] * gTall[0] + g[1] * gTall[1] + g[2] * gTall[2];
      if (fabsf(d) > 0.5f) { turnStep = 2; modeStart = now; PLAY(J_NO); }
      else {
        for (int i = 0; i < 3; i++) gWide[i] = g[i];
        wideRot = rot; turnSet = true;
        turnStep = 3; modeStart = now; PLAY(J_WIN);
      }
    }
  } else if (turnStep == 2) {
    if (since(now, modeStart) > 1800) { turnStep = 0; applyRotation(0); }
  } else if (since(now, modeStart) > 1100) finishTurn();
}
void drawSignBg();
void drawTurn(uint32_t now) {
  drawSignBg();
  bool w = isWideScreen();
  drawTitle("Turn setup", w ? 8 : 12, C_ORANGE);
  int cx = SCR_W / 2;
  if (turnStep == 0) {
    drawWrap("Hold it tall like this, screen facing you.", cx, w ? 36 : 44, 1, C_CREAM, SCR_W - 20);
    int bob = (now / 300) % 2 * 3;
    cv.fillTriangle(cx, 96 - bob, cx - 12, 116 - bob, cx + 12, 116 - bob, TFT_YELLOW);
    cv.fillRect(cx - 4, 116 - bob, 9, 20, TFT_YELLOW);
    textC("This way up", 146, 1, TFT_YELLOW);
    textC(DEV("Then press Enter", "Then press FRONT"), 176, 1, TFT_GREEN);
    textC(DEV("Esc: skip", "FRONT+SIDE: skip"), SCR_H - 18, 1, C_DIM);
  } else if (turnStep == 1) {
    drawWrap("Turn it on its side until this reads the right way up.", cx, 32, 1, C_CREAM, SCR_W - 20);
    int bob = (now / 300) % 2 * 3;
    cv.fillTriangle(cx, 66 - bob, cx - 9, 80 - bob, cx + 9, 80 - bob, TFT_YELLOW);
    textC(DEV("\x1A flip the screen", "SIDE: flip the screen"), SCR_H - 34, 1, C_DIM);
    textC(DEV("Enter: it's right", "FRONT: it's right"), SCR_H - 20, 1, TFT_GREEN);
  } else if (turnStep == 2) {
    drawWrap("That's the same way as before. Let's try again.", cx, w ? 50 : 90, 1, TFT_YELLOW, SCR_W - 20);
  } else {
    textC("All set!", w ? 60 : 110, 2, TFT_GREEN);
  }
}

// ============================================================ INPUT
void pollImu(uint32_t now) {
  shaken = false;
  M5.Imu.update();
  float x, y, z;
  if (!M5.Imu.getAccel(&x, &y, &z)) return;
  rv[0] = x; rv[1] = y; rv[2] = z;
  if (!imuSeen) {
    imuSeen = true;
    for (int i = 0; i < 3; i++) { fv[i] = rv[i]; prv[i] = rv[i]; }
    return;
  }
  for (int i = 0; i < 3; i++) fv[i] += (rv[i] - fv[i]) * 0.3f;
  float d = fabsf(x - prv[0]) + fabsf(y - prv[1]) + fabsf(z - prv[2]);
  prv[0] = x; prv[1] = y; prv[2] = z;
  if (d > SHAKE_THRESH && now - lastShake > 350) { lastShake = now; shaken = true; }
}

void applyBrightVal(int v) { if (v != curBright) { curBright = v; M5.Display.setBrightness(v); } }
bool dimAllowed() { return mode == M_MAIN || mode == M_DEAD || mode == M_SPLASH; }
void updateBrightness(uint32_t now) {
  int full = BRI_VAL[clampi(briIdx, 1, 4)];
  uint32_t idleMs = since(now, lastInput);
  dimmed = dimAllowed() && idleMs > DIM_MS;                    // 30 s: one step dimmer
  screenDark = dimmed && idleMs > OFF_MS;                      // 1 min: dark (the pet keeps living; alert beeps still sound)
  int v = screenDark ? 0 : dimmed ? (briIdx > 1 ? BRI_VAL[briIdx - 1] : 14) : full;
  applyBrightVal(v);
}
void wakeUp(uint32_t now) {
  lastInput = now;
  dimmed = false; screenDark = false;
  updateBrightness(now);
}

void readInput(uint32_t now) {
  evAc = evAh = evBc = evBh = evChord = evTop = false;
  evAp = evBp = false;
  evLeft = evRight = evUp = evDown = false;
  evKey = 0;
  pollImu(now);
  bool pA = M5.BtnA.wasPressed(), pB = M5.BtnB.wasPressed();
  bool aD = M5.BtnA.isPressed(),  bD = M5.BtnB.isPressed();

  bool kA = false, kAh = false, kB = false, kBh = false, kCh = false, kAny = false;
  bool kL = false, kR = false, kU = false, kD = false, kTop = false;
#if HAS_CP_LIB
  if (IS_CARDPUTER) {
    // The Cardputer's top-right button is its "A" button (G0): it is the menu button here.
    if (pA) { kTop = true; kAny = true; }
    pA = false; aD = false;
    if (M5Cardputer.Keyboard.isChange() && M5Cardputer.Keyboard.isPressed()) {
      Keyboard_Class::KeysState ks = M5Cardputer.Keyboard.keysState();
      kAny = true;
      bool careScreen = (mode == M_MAIN && stage >= 1);      // Enter/Space never feed: care uses F E C R
      if (ks.enter && !careScreen) kA = true;
      if (ks.del) kCh = true;
      for (auto c : ks.word) {
        if (c >= 'A' && c <= 'Z') c += 32;
        if (c >= 'a' && c <= 'z') evKey = c;
        if (c == '`' || c == 'm') kCh = true;
        else if (c == ' ') { if (mode == M_GAME || mode == M_LINK) kA = true; }
        else if (mode != M_MAIN && c == ';') { kU = true; kBh = true; }
        else if (mode != M_MAIN && c == '.') { kD = true; kB = true; }
        else if (mode != M_MAIN && c == ',') { kL = true; kBh = true; }
        else if (mode != M_MAIN && c == '/') { kR = true; kB = true; }
        else if (mode == M_MAIN && c == 'f') kA = true;
        else if (mode == M_MAIN && c == 'e') kAh = true;
        else if (mode == M_MAIN && c == 'c') { kB = true; }
        else if (mode == M_MAIN && c == 'r') kBh = true;
      }
    }
  }
#endif
  bool hidden = (mode == M_MAIN && barsHidden && stage >= 1);
  if (pA || pB || kAny) {
    if (dimmed) {                                   // first press when dim or dark: only wakes the screen
      if (pA || pB) suppress = true;
      kA = kAh = kB = kBh = kCh = kL = kR = kU = kD = kTop = false; evKey = 0;
      wakeUp(now);
      return;
    }
    if (hidden) {                                   // next press: only show the circles
      if (pA || pB) suppress = true;
      kA = kAh = kB = kBh = kCh = kL = kR = kU = kD = kTop = false; evKey = 0;
      lastInput = now; barsHidden = false;
      return;
    }
    lastInput = now;
  } else if (shaken && dimmed) {
    wakeUp(now);
    shaken = false;
  }
  evAc = kA; evAh = kAh; evBc = kB; evBh = kBh; evChord = kCh; evTop = kTop;
  evLeft = kL; evRight = kR; evUp = kU; evDown = kD;
  evAp = kA; evBp = kB || kR;
  if (IS_CARDPUTER) return;
  // A + B: only when both go down close together (so holding one button and tapping the other in a game is not a chord)
  static uint32_t downA = 0, downB = 0;
  if (pA) downA = now;
  if (pB) downB = now;
  if (((pA && bD) || (pB && aD)) && (uint32_t)(downA > downB ? downA - downB : downB - downA) < 300) {
    if (!suppress) evChord = true;
    suppress = true;
  }
  if (suppress) {
    if (!aD && !bD) suppress = false;
    return;
  }
  evAp = pA; evBp = pB;            // pressed right now (games that need quick taps)
  evAc = evAc || M5.BtnA.wasClicked();
  evAh = evAh || M5.BtnA.wasHold();
  evBc = evBc || M5.BtnB.wasClicked();
  evBh = evBh || M5.BtnB.wasHold();
}
// held-down state for games (A/B, or Cardputer arrow keys)
void steerKeys(bool* left, bool* right) {
  *left = !IS_CARDPUTER && M5.BtnA.isPressed();
  *right = M5.BtnB.isPressed() && !IS_CARDPUTER;
#if HAS_CP_LIB
  if (IS_CARDPUTER) {
    *left = M5Cardputer.Keyboard.isKeyPressed(',') || M5Cardputer.Keyboard.isKeyPressed('a');
    *right = M5Cardputer.Keyboard.isKeyPressed('/') || M5Cardputer.Keyboard.isKeyPressed('d');
  }
#endif
}
bool keyHeld(char c) {
#if HAS_CP_LIB
  if (IS_CARDPUTER) return M5Cardputer.Keyboard.isKeyPressed(c);
#endif
  return false;
}
// "pick" in games: A click, Enter/Space
bool evPick() { return evAc || evAh; }
// "next": B click or right/down arrow
bool evNext() { return evBc; }
bool evPrev() { return evBh; }
// ============================================================ ART: ACORN
void drawNutBody(int x, int gy) {
  cv.fillEllipse(x, gy - 15, 14, 16, rgb(70, 35, 15));
  cv.fillEllipse(x, gy - 15, 13, 15, C_NUT);
  cv.fillEllipse(x - 5, gy - 17, 3, 8, C_NUTL);
}
void drawNutCap(int x, int y) {
  cv.fillRect(x - 2, y - 7, 5, 8, rgb(70, 35, 15));
  cv.fillRect(x - 1, y - 6, 3, 7, C_CAP);
  cv.fillRoundRect(x - 16, y, 32, 15, 8, rgb(70, 35, 15));
  cv.fillRoundRect(x - 15, y + 1, 30, 13, 7, C_CAP);
  for (int i = -12; i <= 12; i += 6) cv.drawLine(x + i, y + 3, x + i + 3, y + 12, C_CAPD);
}
void drawCracks(int x, int gy, int cracks) {
  if (cracks <= 0) return;
  int px[5] = {x + 1, x - 3, x + 2, x - 2, x + 1};
  int py[5] = {gy - 22, gy - 17, gy - 12, gy - 7, gy - 2};
  int segs = (cracks >= 2) ? 4 : 2;
  for (int i = 0; i < segs; i++) {
    cv.drawLine(px[i] + 1, py[i], px[i + 1] + 1, py[i + 1], C_GLOW);
    cv.drawLine(px[i], py[i], px[i + 1], py[i + 1], C_DARK);
  }
  if (cracks >= 2) {
    cv.drawLine(x - 3, gy - 17, x - 9, gy - 15, C_DARK);
    cv.drawLine(x + 2, gy - 12, x + 8, gy - 10, C_DARK);
  }
}
void drawAcorn(int cx, int gy, uint32_t t, int cracks, int amp) {
  int x = cx + (amp ? (int)(sinf(t * 0.06f) * amp) : 0);
  drawNutBody(x, gy);
  drawCracks(x, gy, cracks);
  drawNutCap(x, gy - 36);
}
void drawNutHalf(int cx, int gy, int side, int dx, int dy) {
  int x = cx + dx;
  if (side < 0) cv.setClipRect(0, 0, x + 1, SCR_H);
  else          cv.setClipRect(x, 0, SCR_W - x, SCR_H);
  drawNutBody(x, gy + dy);
  cv.clearClipRect();
  cv.drawFastVLine(x, gy + dy - 28, 28, C_NUTL);
}
void drawSmallAcorn(int x, int y, uint16_t body) {
  cv.fillCircle(x, y + 1, 4, rgb(70, 35, 15));
  cv.fillCircle(x, y + 1, 3, body);
  cv.fillRect(x - 4, y - 3, 9, 3, C_CAP);
}
void drawBigAcorn(int x, int y, uint16_t body) {      // easier to see in Catch Nuts
  cv.fillEllipse(x, y + 2, 7, 8, rgb(70, 35, 15));
  cv.fillEllipse(x, y + 2, 6, 7, body);
  cv.fillEllipse(x - 2, y + 1, 1, 3, C_NUTL);
  cv.fillRoundRect(x - 8, y - 7, 16, 6, 3, rgb(70, 35, 15));
  cv.fillRoundRect(x - 7, y - 6, 14, 4, 2, C_CAP);
  cv.fillRect(x - 1, y - 10, 2, 4, C_CAPD);
}
void drawHugeAcorn(int x, int y, uint16_t body) {      // the big, fast acorn in Acorn Drop
  uint16_t out = rgb(70, 35, 15);
  cv.fillEllipse(x, y + 4, 11, 12, out);
  cv.fillEllipse(x, y + 4, 10, 11, body);
  cv.fillEllipse(x - 4, y + 2, 2, 5, C_NUTL);
  cv.fillRoundRect(x - 12, y - 10, 24, 9, 4, out);
  cv.fillRoundRect(x - 11, y - 9, 22, 7, 3, C_CAP);
  for (int i = -8; i <= 8; i += 4) cv.drawLine(x + i, y - 8, x + i + 2, y - 3, C_CAPD);
  cv.fillRect(x - 1, y - 15, 3, 6, C_CAPD);
}
// A little star: bright centre, four short points that fade at the tips.
void drawSparkle(int x, int y, int s, uint16_t col) {
  if (s < 1) s = 1;
  uint16_t soft = mix565(col, TFT_WHITE, 8), dim = mix565(col, TFT_BLACK, 4);
  cv.fillCircle(x, y, s > 3 ? 2 : 1, TFT_WHITE);
  for (int i = 1; i <= s; i++) {
    uint16_t c = (i <= s / 2 + 1) ? col : dim;
    if (i > s - 1 && s > 2) c = soft;
    cv.drawPixel(x + i, y, c); cv.drawPixel(x - i, y, c);
    cv.drawPixel(x, y + i, c); cv.drawPixel(x, y - i, c);
  }
  if (s >= 3) { cv.drawPixel(x + 1, y + 1, soft); cv.drawPixel(x - 1, y - 1, soft); cv.drawPixel(x + 1, y - 1, soft); cv.drawPixel(x - 1, y + 1, soft); }
}
// twinkle that grows and shrinks over time
void drawTwinkle(int x, int y, uint32_t t, int phase, uint16_t col) {
  int k = (int)((t / 90 + phase * 5) % 12);
  int s = k < 6 ? k / 2 : (11 - k) / 2;
  if (s > 0) drawSparkle(x, y, s + 1, col);
}
// the golden acorn shine: soft glow, highlight, twinkles at the edge (nothing hovering above)
void drawGoldShine(int x, int y, uint32_t t) {
  cv.drawCircle(x, y, 12, mix565(C_GOLD, C_GLOW, 8));
  drawTwinkle(x - 11, y - 6, t, 0, TFT_WHITE);
  drawTwinkle(x + 10, y - 9, t, 4, C_GLOW);
  drawTwinkle(x + 12, y + 5, t, 7, TFT_WHITE);
  drawTwinkle(x - 9, y + 8, t, 10, C_GLOW);
}
void drawLeaf(int x, int y, uint16_t col) {
  cv.fillEllipse(x, y, 5, 3, col);
  cv.drawFastHLine(x - 4, y, 8, C_TRUNKD);
}
void drawSkiggles(int x, int y, uint32_t t) {          // skiggles: comic motion lines
  for (int i = 0; i < 3; i++) {
    int yy = y - i * 8, ph = ((t / 90) + i) % 2;
    cv.drawLine(x, yy, x + 4, yy - 3 + ph * 2, TFT_WHITE);
    cv.drawLine(x + 4, yy - 3 + ph * 2, x + 8, yy, TFT_WHITE);
    cv.drawLine(x + 8, yy, x + 12, yy - 3 + ph * 2, TFT_WHITE);
  }
}

// ============================================================ ART: SQUIRREL
uint16_t F_BODY, F_BODYD, F_TAIL, F_OUT, F_HI;
void setFur(int f) {
  if (f == 1)      { F_BODY = rgb(152, 152, 158); F_BODYD = rgb(116, 116, 124); F_TAIL = rgb(128, 128, 136); F_OUT = rgb(40, 38, 44); F_HI = rgb(190, 190, 196); }
  else if (f == 2) { F_BODY = rgb(74, 70, 76);    F_BODYD = rgb(50, 46, 54);    F_TAIL = rgb(60, 56, 64);    F_OUT = rgb(18, 16, 22); F_HI = rgb(110, 106, 114); }
  else             { F_BODY = rgb(226, 128, 44);  F_BODYD = rgb(190, 96, 30);   F_TAIL = rgb(200, 100, 32);  F_OUT = rgb(70, 35, 15); F_HI = rgb(245, 160, 80); }
}

// Wardrobe looks (index = WARD[].look). Drawn on our squirrel only.
void drawLook(int look, int x, int y, int w, int h, int cx, int ey, int ex1, int ex2) {
  switch (look) {
    case 0: cv.fillTriangle(x + 4, y - 2, x + 10, y - 6, x + 10, y + 2, C_PINK);            // little bow
            cv.fillTriangle(x + 16, y - 2, x + 10, y - 6, x + 10, y + 2, C_PINK); cv.fillCircle(x + 10, y - 2, 2, C_RED); break;
    case 1: cv.fillRect(cx - 1, y - 9, 2, 4, C_CAPD); cv.fillRoundRect(cx - 6, y - 6, 12, 7, 3, C_CAP); break;   // tiny acorn cap
    case 2: cv.fillEllipse(cx, y + h - 12, 7, 5, C_LEAF1); cv.drawFastVLine(cx, y + h - 16, 8, C_TREE); break; // leaf bib
    case 3: { int ys = y + h - 8;                                                                  // red scarf
            cv.fillRect(x + 1, ys - 1, w - 2, 6, F_OUT); cv.fillRect(x + 2, ys, w - 4, 4, C_RED);
            cv.fillRect(x + w - 11, ys + 3, 7, 11, F_OUT); cv.fillRect(x + w - 10, ys + 4, 5, 9, C_RED); break; }
    case 4: cv.fillRoundRect(ex1 - 6, ey - 3, ex2 - ex1 + 12, 6, 2, rgb(230, 70, 30));               // red wrap shades
            cv.drawFastHLine(ex1 - 4, ey - 2, 5, rgb(255, 190, 90)); break;
    case 5: cv.fillEllipse(cx, y - 3, 9, 5, rgb(140, 95, 50));                                      // pinecone cap
            for (int i = -6; i <= 6; i += 3) cv.drawLine(cx + i, y - 7, cx + i + 1, y, C_CAPD); break;
    case 6: cv.fillTriangle(x + 2, y + h - 12, x + w - 2, y + h - 12, cx, y + h - 3, C_JAY); break;  // bandana
    case 7: cv.fillRoundRect(x + 2, y - 6, w - 4, 10, 4, rgb(240, 140, 40));                         // squirrel-ear beanie
            cv.fillTriangle(x + 4, y - 4, x + 8, y - 12, x + 12, y - 4, rgb(240, 140, 40));
            cv.fillTriangle(x + w - 12, y - 4, x + w - 8, y - 12, x + w - 4, y - 4, rgb(240, 140, 40)); break;
    case 8: cv.fillRoundRect(x + w - 6, y + h / 3, 10, 14, 3, rgb(60, 110, 60)); break;             // backpack
    case 9: cv.fillEllipse(cx, y - 1, w / 2 - 2, 7, rgb(40, 120, 200));                             // bike helmet
            cv.drawFastHLine(cx - 8, y - 3, 16, TFT_WHITE); break;
    case 10: cv.fillRoundRect(x + 1, y - 7, w - 2, 11, 5, rgb(240, 140, 40));                        // SHXP squirrel hat
             cv.fillRect(cx - 4, y - 5, 8, 4, rgb(250, 235, 210));
             cv.fillRect(x, y + 2, 3, 12, rgb(240, 140, 40)); cv.fillRect(x + w - 3, y + 2, 3, 12, rgb(240, 140, 40));
             cv.fillCircle(x + 1, y + 15, 2, rgb(240, 140, 40)); cv.fillCircle(x + w - 2, y + 15, 2, rgb(240, 140, 40)); break;
    case 11: cv.drawCircle(ex1, ey, 4, rgb(200, 200, 200)); cv.drawCircle(ex2, ey, 4, rgb(200, 200, 200));   // reading glasses
             cv.drawFastHLine(ex1 + 4, ey, ex2 - ex1 - 8, rgb(200, 200, 200)); break;
    case 12: cv.fillRoundRect(x + 2, y + h / 2, w - 4, h / 2 - 3, 6, rgb(170, 60, 60));             // cozy sweater
             for (int i = x + 6; i < x + w - 6; i += 5) cv.drawPixel(i, y + h / 2 + 4, C_CREAM); break;
    case 13: for (int i = 0; i < 5; i++) cv.fillCircle(x + 6 + i * (w - 12) / 4, y - 2, 2, (i % 2) ? C_PINK : rgb(250, 230, 90)); break; // flower crown
    case 14: cv.fillEllipse(cx, y - 1, w / 2 + 4, 3, rgb(235, 210, 140)); cv.fillRoundRect(cx - 8, y - 9, 16, 9, 3, rgb(235, 210, 140)); break; // sun hat
    case 15: cv.fillEllipse(cx, y - 4, 9, 7, C_ORANGE); cv.fillRect(cx - 1, y - 13, 2, 4, C_TREE); break;   // pumpkin hat
    case 16: cv.drawLine(x + 4, y + 4, cx, y - 6, rgb(60, 60, 60)); cv.drawLine(cx, y - 6, x + w - 4, y + 4, rgb(60, 60, 60));
             cv.fillCircle(x + 3, y + 7, 5, rgb(240, 240, 250)); cv.fillCircle(x + w - 3, y + 7, 5, rgb(240, 240, 250)); break; // earmuffs
    case 17: break;                                                                                // plush: shown beside him
    case 18: cv.drawLine(x + 6, y + h / 2, cx, y + h / 2 + 6, C_GOLD); cv.drawLine(cx, y + h / 2 + 6, x + w - 6, y + h / 2, C_GOLD);
             cv.fillCircle(cx, y + h / 2 + 8, 3, C_GOLD); break;                                   // golden acorn necklace
    case 19: cv.fillRoundRect(x - 3, y + h / 3, w + 6, h * 2 / 3, 8, rgb(160, 95, 50));             // riding-squirrel suit
             cv.fillCircle(cx, y + h / 2, 5, rgb(245, 120, 30)); break;
    case 20: cv.fillRoundRect(x - 2, y - 4, w + 4, h + 4, 10, rgb(230, 175, 130));                  // buck-tooth suit (face window)
             cv.fillRect(cx - 4, ey + 8, 8, 6, TFT_WHITE); cv.fillRoundRect(x + 4, ey - 6, w - 8, 12, 4, rgb(250, 230, 210)); break;
    case 21: cv.drawLine(x + 6, y + h / 2 - 2, cx, y + h / 2 + 5, rgb(60, 60, 60));                // latchkey necklace: a string and a key
             cv.drawLine(cx, y + h / 2 + 5, x + w - 6, y + h / 2 - 2, rgb(60, 60, 60));
             cv.drawCircle(cx, y + h / 2 + 7, 2, rgb(200, 200, 205)); cv.drawFastVLine(cx, y + h / 2 + 9, 5, rgb(200, 200, 205));
             cv.drawPixel(cx + 1, y + h / 2 + 12, rgb(200, 200, 205)); cv.drawPixel(cx + 1, y + h / 2 + 13, rgb(200, 200, 205)); break;
    case 22: for (int k = -1; k <= 1; k += 2) {                                                    // alien antennae
               int bx = cx + k * 5; cv.drawLine(bx, y - 1, bx + k * 3, y - 11, rgb(60, 60, 60));
               cv.fillCircle(bx + k * 3, y - 12, 2, rgb(130, 230, 90)); }
             cv.fillRoundRect(cx - 8, y - 3, 16, 3, 1, rgb(60, 60, 60)); break;
  }
}
void drawAccessories(int x, int y, int w, int h, int cx, int ey, int ex1, int ex2) {
  for (int i = 0; i < NWARD; i++) if ((pet.worn >> i) & 1) drawLook(WARD[i].look, x, y, w, h, cx, ey, ex1, ex2);
}

// pose: 0 idle, 1 asleep, 2 eating, 3 running, 4 cheering
// mood: 0 happy, 1 okay, 2 sad      flags: 1 = our pet (accessories, whiskers)
void drawSquirrel(int st, int cx, int gy, uint32_t t, int pose, int mood, int bounce, int flags) {
  if (st <= 0) { drawAcorn(cx, gy, t, 0, 0); return; }
  int w  = (st == 1) ? 30 : (st == 2) ? 40 : 50;
  int h  = (st == 1) ? 26 : (st == 2) ? 34 : 42;
  int tr = (st == 1) ? 9  : (st == 2) ? 12 : 15;
  if (pose == 1) h -= 3;
  if (pose == 3) { w += 2; h -= 2; }
  if (mood == 2 && pose == 0) h -= 2;                    // slumped
  int x = cx - w / 2;
  int y = gy - h - bounce;
  int sway = (t / 400) % 2;

  int tx = x + w + 1, ty = y + h - tr + 2, tr2 = (tr * 3) / 4;      // tail
  if (mood == 2 && pose == 0) ty += 3;
  cv.fillCircle(tx, ty, tr + 1, F_OUT);
  cv.fillCircle(tx - sway, ty - tr, tr2 + 1, F_OUT);
  cv.fillCircle(tx, ty, tr, F_TAIL);
  cv.fillCircle(tx - sway, ty - tr, tr2, F_TAIL);
  cv.fillCircle(tx - 1, ty - 1, tr / 2, F_BODY);
  cv.fillCircle(tx - sway - 1, ty - tr - 1, tr2 / 2, F_BODY);
  cv.fillCircle(tx - sway - 2, ty - tr - tr2 / 2, tr / 5 + 1, F_HI);

  int f1 = 0, f2 = 0;                                                // feet
  if (pose == 3) { int ph = (t / 90) % 2; f1 = ph ? -2 : 1; f2 = ph ? 1 : -2; }
  cv.fillRoundRect(x + 1, y + h - 4 + f1, 12, 6, 3, F_OUT);
  cv.fillRoundRect(x + w - 13, y + h - 4 + f2, 12, 6, 3, F_OUT);
  cv.fillRoundRect(x + 2, y + h - 3 + f1, 10, 4, 2, F_TAIL);
  cv.fillRoundRect(x + w - 12, y + h - 3 + f2, 10, 4, 2, F_TAIL);

  cv.fillTriangle(x + 1, y + 4, x + 8, y - 10, x + 16, y + 4, F_OUT);    // ears
  cv.fillTriangle(x + w - 16, y + 4, x + w - 8, y - 10, x + w - 1, y + 4, F_OUT);
  cv.fillTriangle(x + 3, y + 4, x + 8, y - 7, x + 14, y + 4, F_BODY);
  cv.fillTriangle(x + w - 14, y + 4, x + w - 8, y - 7, x + w - 3, y + 4, F_BODY);
  cv.fillTriangle(x + 6, y + 3, x + 8, y - 3, x + 11, y + 3, C_PINK);
  cv.fillTriangle(x + w - 11, y + 3, x + w - 8, y - 3, x + w - 6, y + 3, C_PINK);

  int br = (st == 1) ? 11 : (st == 2) ? 14 : 17;                     // body
  cv.fillRoundRect(x - 1, y - 1, w + 2, h + 2, br + 1, F_OUT);
  cv.fillRoundRect(x, y, w, h, br, F_BODYD);
  cv.fillRoundRect(x, y, w, h - 4, br, F_BODY);
  cv.fillRoundRect(x + w / 4, y + h / 2 - 1, w / 2, h / 2 - 2, 6, C_BELLY);
  cv.drawFastHLine(x + 6, y + 2, w / 3, F_HI);

  bool closed = (pose == 1) || ((t % 3200) < 150);                   // face
  int r = (st == 1) ? 4 : 3;
  int ey = y + h / 3, ex1 = x + (w * 3) / 10, ex2 = x + (w * 7) / 10;
  cv.fillCircle(ex1 - 4, ey + r + 1, 2, C_PINK);
  cv.fillCircle(ex2 + 4, ey + r + 1, 2, C_PINK);
  if (closed) {
    cv.drawFastHLine(ex1 - 3, ey, 7, F_OUT);
    cv.drawFastHLine(ex2 - 3, ey, 7, F_OUT);
  } else {
    cv.fillCircle(ex1, ey, r + 1, C_BELLY);
    cv.fillCircle(ex2, ey, r + 1, C_BELLY);
    cv.fillCircle(ex1, ey, r, C_DARK);
    cv.fillCircle(ex2, ey, r, C_DARK);
    cv.fillCircle(ex1 - 1, ey - 1, (r >= 4) ? 2 : 1, TFT_WHITE);
    cv.fillCircle(ex2 - 1, ey - 1, (r >= 4) ? 2 : 1, TFT_WHITE);
  }
  int ny = ey + r + 3;
  cv.fillCircle(cx, ny, 2, C_DARK);
  int my = ny + 4;
  if (st >= 2) { cv.fillRect(cx - 2, my, 5, 4, F_OUT); cv.fillRect(cx - 1, my, 3, 3, TFT_WHITE); }
  if (mood == 0 || pose == 4 || pose == 2) {
    cv.drawLine(cx - 5, my - 1, cx - 1, my + 1, C_DARK);
    cv.drawLine(cx + 5, my - 1, cx + 1, my + 1, C_DARK);
  } else if (mood == 1) {
    cv.drawFastHLine(cx - 5, my, 4, C_DARK);
    cv.drawFastHLine(cx + 2, my, 4, C_DARK);
  } else {
    cv.drawLine(cx - 5, my + 2, cx - 1, my, C_DARK);
    cv.drawLine(cx + 5, my + 2, cx + 1, my, C_DARK);
  }
  if ((flags & 1) && isElder()) {                                    // grey whiskers
    cv.drawLine(cx - 4, ny + 1, cx - 12, ny - 1, TFT_LIGHTGREY);
    cv.drawLine(cx - 4, ny + 2, cx - 12, ny + 4, TFT_LIGHTGREY);
    cv.drawLine(cx + 4, ny + 1, cx + 12, ny - 1, TFT_LIGHTGREY);
    cv.drawLine(cx + 4, ny + 2, cx + 12, ny + 4, TFT_LIGHTGREY);
  }

  int py = y + h - 9;                                                // paws
  if (pose == 2) {
    int ar = 4 - (int)(3 * fxEat), ay = y + h / 2 + 4;
    if (ar > 0) {
      cv.fillCircle(cx, ay, ar + 1, F_OUT);
      cv.fillCircle(cx, ay, ar, C_NUT);
      cv.fillRect(cx - ar, ay - ar - 1, ar * 2 + 1, 3, C_CAP);
    }
    cv.fillCircle(cx - 7, ay + 2, 3, F_OUT); cv.fillCircle(cx - 7, ay + 2, 2, F_BODY);
    cv.fillCircle(cx + 7, ay + 2, 3, F_OUT); cv.fillCircle(cx + 7, ay + 2, 2, F_BODY);
  } else if (pose == 4) {
    int up = ((t / 150) % 2) ? 2 : 0;
    cv.fillEllipse(x - 3, y + h / 3 - up, 4, 7, F_OUT);
    cv.fillEllipse(x - 3, y + h / 3 - up, 3, 6, F_BODY);
    cv.fillEllipse(x + w + 3, y + h / 3 - up, 4, 7, F_OUT);
    cv.fillEllipse(x + w + 3, y + h / 3 - up, 3, 6, F_BODY);
  } else {
    cv.fillCircle(cx - 6, py, 3, F_OUT); cv.fillCircle(cx - 6, py, 2, F_BODY);
    cv.fillCircle(cx + 6, py, 3, F_OUT); cv.fillCircle(cx + 6, py, 2, F_BODY);
  }
  if (flags & 1) drawAccessories(x, y, w, h, cx, ey, ex1, ex2);
}

void drawPet(int cx, int gy, uint32_t t, int pose, int mood, int bounce) {
  setFur(fur);
  drawSquirrel(stage, cx, gy, t, pose, mood, bounce, 1);
}
void drawOtherSquirrel(int cx, int gy, uint32_t t, int otherFur, int pose, int bounce) {
  setFur(otherFur);
  drawSquirrel(1, cx, gy, t, pose, 0, bounce, 0);
  setFur(fur);
}

// ============================================================ ART: ANIMALS
void drawChip(int x, int gy, int bob) {
  cv.fillRoundRect(x - 1, gy - 11 - bob, 17, 11, 5, rgb(70, 35, 15));
  cv.fillRoundRect(x, gy - 10 - bob, 15, 9, 4, C_CHIP);
  cv.fillCircle(x + 15, gy - 9 - bob, 5, rgb(70, 35, 15));
  cv.fillCircle(x + 15, gy - 9 - bob, 4, C_CHIP);
  cv.drawFastHLine(x + 2, gy - 8 - bob, 11, C_DARK);
  cv.drawFastHLine(x + 2, gy - 6 - bob, 11, C_PALE);
  cv.fillCircle(x + 17, gy - 10 - bob, 1, TFT_BLACK);
  cv.drawLine(x, gy - 8 - bob, x - 5, gy - 14 - bob, C_CHIP);
}
void drawBird(int x, int y, int flap, uint16_t body, uint16_t wing) {
  cv.fillEllipse(x, y, 7, 4, body);
  cv.fillCircle(x + 7, y - 2, 3, body);
  cv.fillTriangle(x + 9, y - 2, x + 13, y - 1, x + 9, y, C_GOLD);
  cv.fillTriangle(x - 2, y, x + 3, y, x - 1, y + (flap ? -8 : 6), wing);
  cv.fillTriangle(x - 7, y, x - 12, y - 3, x - 12, y + 2, wing);
  cv.drawPixel(x + 8, y - 3, TFT_BLACK);
}
void drawDeer(int x, int gy) {
  uint16_t c = rgb(170, 120, 70);
  cv.fillRect(x - 12, gy - 14, 3, 14, c); cv.fillRect(x + 8, gy - 14, 3, 14, c);
  cv.fillRect(x - 7, gy - 14, 3, 14, c);  cv.fillRect(x + 3, gy - 14, 3, 14, c);
  cv.fillRoundRect(x - 14, gy - 26, 28, 14, 6, c);
  cv.fillTriangle(x + 9, gy - 24, x + 22, gy - 12, x + 14, gy - 26, c);     // neck down to drink
  cv.fillEllipse(x + 22, gy - 9, 5, 4, c);
  cv.fillTriangle(x + 19, gy - 13, x + 17, gy - 19, x + 22, gy - 13, c);
  cv.fillCircle(x - 14, gy - 22, 3, TFT_WHITE);
  cv.drawPixel(x + 23, gy - 10, TFT_BLACK);
}
void drawHeron(int x, int gy) {
  uint16_t c = rgb(120, 140, 170);
  cv.drawLine(x - 2, gy, x - 2, gy - 14, C_DARK); cv.drawLine(x + 3, gy, x + 3, gy - 14, C_DARK);
  cv.fillEllipse(x, gy - 19, 9, 6, c);
  cv.drawLine(x + 6, gy - 22, x + 9, gy - 34, c); cv.drawLine(x + 7, gy - 22, x + 10, gy - 34, c);
  cv.fillCircle(x + 10, gy - 36, 3, c);
  cv.fillTriangle(x + 12, gy - 37, x + 21, gy - 35, x + 12, gy - 34, C_GOLD);
  cv.drawLine(x + 8, gy - 38, x + 3, gy - 40, C_DARK);
  cv.drawPixel(x + 11, gy - 37, TFT_BLACK);
}
void drawOwl(int x, int y, uint32_t t) {
  uint16_t c = rgb(110, 85, 60);
  cv.fillEllipse(x, y, 8, 10, c);
  cv.fillTriangle(x - 8, y - 6, x - 6, y - 13, x - 2, y - 8, c);
  cv.fillTriangle(x + 8, y - 6, x + 6, y - 13, x + 2, y - 8, c);
  bool blink = (t % 2000) < 150;
  if (!blink) { cv.fillCircle(x - 3, y - 3, 3, C_GOLD); cv.fillCircle(x + 3, y - 3, 3, C_GOLD);
                cv.fillCircle(x - 3, y - 3, 1, TFT_BLACK); cv.fillCircle(x + 3, y - 3, 1, TFT_BLACK); }
  cv.fillTriangle(x - 1, y, x + 1, y, x, y + 3, C_ORANGE);
}
void drawRock(int x, int gy, int s) {
  cv.fillEllipse(x, gy - s / 2, s, s / 2 + 2, T(rgb(95, 95, 100)));
  cv.fillEllipse(x - 1, gy - s / 2 - 1, s - 2, s / 2, T(C_ROCK));
}
void drawBench(int x, int gy) {
  cv.fillRect(x - 12, gy - 9, 2, 9, T(C_TRUNKD)); cv.fillRect(x + 10, gy - 9, 2, 9, T(C_TRUNKD));
  cv.fillRect(x - 14, gy - 10, 28, 3, T(C_TRUNK));
  cv.fillRect(x - 14, gy - 18, 28, 3, T(C_TRUNK));
  cv.fillRect(x - 13, gy - 18, 2, 9, T(C_TRUNKD)); cv.fillRect(x + 11, gy - 18, 2, 9, T(C_TRUNKD));
}
void drawLamp(int x, int gy) {
  cv.fillRect(x - 1, gy - 46, 3, 46, T(rgb(50, 50, 55)));
  cv.fillRect(x - 5, gy - 52, 11, 7, T(rgb(50, 50, 55)));
  if (tint > 0) {
    cv.fillCircle(x, gy - 48, 9, mix565(T(C_SKY), C_GLOW, 6));
    cv.fillRect(x - 3, gy - 50, 7, 4, C_GLOW);
  } else {
    cv.fillRect(x - 3, gy - 50, 7, 4, rgb(220, 220, 210));
  }
}
void drawSign(int x, int gy) {
  cv.fillRect(x, gy - 20, 3, 20, T(C_TRUNKD));
  cv.fillRect(x - 9, gy - 24, 20, 10, T(rgb(70, 35, 15)));
  cv.fillRect(x - 8, gy - 23, 18, 8, T(rgb(235, 215, 165)));
  cv.drawFastHLine(x - 6, gy - 21, 13, T(C_TRUNKD));
  cv.drawFastHLine(x - 6, gy - 18, 9, T(C_TRUNKD));
}

// ============================================================ ART: TREES
// kind: 0 pine, 1 maple, 2 beech, 3 yellow birch, 4 oak, 5 hemlock
// season colors for leafy trees
// Fall: each leaf clump slowly drifts through the fall colors (a slow shimmer, never a flash).
// The color is a smooth function of where the tree stands, so a tree that slides 1 px (activities,
// scrolling games) only changes a tiny bit instead of jumping to another color every frame (fix #26, 12/9).
uint16_t leafColAt(uint16_t summer, int x, int k) {
  if (season == 2) {
    static const uint16_t tFALL[4] = {rgb(225, 95, 40), rgb(240, 160, 40), rgb(200, 60, 35), rgb(230, 120, 30)};
    uint32_t ph = (uint32_t)(x * 2 + k * 40 + 4000) + nowMs() / 200;   // 64 steps per color (~13 s each); 1 px = 2 steps
    int seg = (ph / 64) & 3, t = (ph % 64) / 4;
    return mix565(tFALL[seg], tFALL[(seg + 1) & 3], t);
  }
  if (season == 0) return mix565(summer, rgb(170, 230, 120), 6);
  return summer;
}
uint16_t leafCol(uint16_t summer, int i) { return leafColAt(summer, 0, i); }
void drawSnowCap(int x, int y, int hw) {
  cv.fillEllipse(x, y, hw, 2, T(C_SNOW));
}
void drawBareTree(int x, int base, int h, bool beech) {        // winter: bare branches with snow
  int tw = imax(3, h / 9);
  uint16_t tr = T(beech ? C_GREYTR : C_TRUNK);
  cv.fillRect(x - tw / 2, base - (h * 2) / 3, tw, (h * 2) / 3 + 1, tr);
  for (int i = 0; i < 4; i++) {
    int by = base - h / 2 - i * h / 9, dir = (i % 2) ? 1 : -1, len = h / 4 - i * 2;
    cv.drawLine(x, by, x + dir * len, by - h / 7, tr);
    cv.drawLine(x + dir * len / 2, by - h / 14, x + dir * len / 2 + dir * 4, by - h / 14 - 6, tr);
    if (snapSnow || snowGround) cv.drawFastHLine(x + dir * len - (dir > 0 ? 3 : 0), by - h / 7 - 1, 4, T(C_SNOW));
  }
}
void drawTree(int kind, int x, int base, int h) {
  int tw = imax(3, h / 9);
  bool snowy = snapSnow;
  if (season == 3 && (kind == 1 || kind == 2 || kind == 3 || kind == 4)) { drawBareTree(x, base, h, kind == 2); return; }
  switch (kind) {
    case 0:   // white pine: stacked triangles
      cv.fillRect(x - tw / 2, base - h / 6, tw, h / 6 + 1, T(C_TRUNK));
      cv.fillTriangle(x, base - h, x - h / 4, base - h / 2, x + h / 4, base - h / 2, T(C_TREE));
      cv.fillTriangle(x, base - (h * 3) / 4, x - h / 3, base - h / 6, x + h / 3, base - h / 6, T(C_TREE));
      cv.fillTriangle(x, base - h, x - h / 14, base - (h * 2) / 3, x + h / 14, base - (h * 2) / 3, T(C_TREE2));
      if (snowy) {
        cv.fillTriangle(x, base - h, x - h / 9, base - (h * 5) / 6, x + h / 9, base - (h * 5) / 6, T(C_SNOW));
        drawSnowCap(x, base - h / 2, h / 5); drawSnowCap(x, base - h / 6, h / 4);
      }
      break;
    case 5:   // hemlock: darker, droopy, three tiers
      cv.fillRect(x - tw / 2, base - h / 7, tw, h / 7 + 1, T(C_TRUNKD));
      for (int i = 0; i < 3; i++) {
        int top = base - h + i * h / 4, bot = top + h / 2 - i * 2, hw = h / 5 + i * h / 12;
        cv.fillTriangle(x + 2, top, x - hw, bot + 3, x + hw, bot + 3, T(C_HEML));
        cv.fillTriangle(x - hw, bot + 3, x - hw + 4, bot + 3, x - hw - 1, bot + 7, T(C_HEML));
        cv.fillTriangle(x + hw, bot + 3, x + hw - 4, bot + 3, x + hw + 1, bot + 7, T(C_HEML));
        if (snowy) drawSnowCap(x, top + 4, hw / 3);
      }
      break;
    case 1:   // maple: round crown, a few orange leaves
      cv.fillRect(x - tw / 2, base - h / 2, tw, h / 2 + 1, T(C_TRUNK));
      cv.fillCircle(x - h / 6, base - (h * 3) / 5, h / 4, T(leafColAt(C_MAPLE, x, 0)));
      cv.fillCircle(x + h / 6, base - (h * 3) / 5, h / 4, T(leafColAt(C_MAPLE, x, 1)));
      cv.fillCircle(x, base - (h * 3) / 4, h / 4 + 1, T(leafColAt(C_TREE2, x, 2)));
      cv.fillCircle(x - h / 8, base - (h * 4) / 5, 2, T(C_MAPLE2));
      cv.fillCircle(x + h / 6, base - (h * 2) / 3, 2, T(C_MAPLE2));
      cv.fillCircle(x - h / 5, base - h / 2 - 2, 2, T(C_MAPLE2));
      break;
    case 2:   // beech: smooth grey trunk, light oval crown
      cv.fillRect(x - tw / 2, base - (h * 3) / 5, tw, (h * 3) / 5 + 1, T(C_GREYTR));
      cv.fillEllipse(x, base - (h * 3) / 4, h / 4, h / 4 + 2, T(leafColAt(C_BEECH, x, 1)));
      cv.fillEllipse(x - 2, base - (h * 4) / 5, h / 8, h / 8, T(rgb(150, 200, 105)));
      break;
    case 3:   // yellow birch: pale trunk with dark dashes
      cv.fillRect(x - tw / 2, base - (h * 2) / 3, tw, (h * 2) / 3 + 1, T(C_PALE));
      for (int i = 4; i < (h * 2) / 3; i += 7) cv.drawFastHLine(x - tw / 2, base - i, imax(2, tw - 1), T(C_DARK));
      cv.fillCircle(x - h / 8, base - (h * 3) / 4, h / 5, T(leafColAt(C_BIRCHL, x, 1)));
      cv.fillCircle(x + h / 8, base - (h * 4) / 5, h / 5, T(leafColAt(C_BIRCHL, x, 1)));
      break;
    default:  // oak: thick trunk, wide crown, acorns
      cv.fillRect(x - tw, base - h / 2, tw * 2, h / 2 + 1, T(C_TRUNK));
      cv.drawFastVLine(x - tw / 2, base - h / 2 + 2, h / 2 - 3, T(C_TRUNKD));
      cv.fillCircle(x - h / 4, base - (h * 3) / 5, h / 4, T(leafColAt(C_TREE, x, 3)));
      cv.fillCircle(x + h / 4, base - (h * 3) / 5, h / 4, T(leafColAt(C_TREE, x, 0)));
      cv.fillCircle(x, base - (h * 3) / 4, h / 4 + 2, T(leafColAt(C_TREE2, x, 1)));
      cv.fillCircle(x - h / 5, base - h / 2 - 1, 2, T(C_NUT));
      cv.fillCircle(x + h / 4, base - (h * 2) / 3, 2, T(C_NUT));
      break;
  }
}

void drawCloud(int x, int y, uint16_t col) {
  cv.fillCircle(x, y, 6, col);
  cv.fillCircle(x + 8, y - 3, 8, col);
  cv.fillCircle(x + 17, y, 6, col);
  cv.fillRect(x, y, 18, 6, col);
}

// ============================================================ ART: THE PLACES
void setScene(int top, int ground, int bottom) { ST = top; G = ground; SB = bottom; SCW = SCR_W; }

static const char* const PLACE_NAMES[NPLACE] = {"the riverbank", "the paved trail", "the hardwood grove", "the pines",
  "Maggie's on the River", "Thompson Park", "the Riverwalk", "the edge of Fort Drum",
  "Poors Island", "the downtown square", "Midtown Towers", "the Thompson Park overlook", "the Thompson Park sled hill",
  "Watertown's Area 51", "Zoo New York",
  "the Ambush Spot", "the Ambush Spot fishing spot", "the trail rest stop", "the Black River Trail fishing spot",
  "the spot on the trail", "the river overlook"};
static const int PLACE_KINDS[NPLACE][4] = { {3, 1, 3, 1}, {1, 0, 3, 1}, {1, 2, 3, 4}, {0, 5, 0, 5},
                                            {0, 5, 1, 3}, {1, 4, 2, 1}, {1, 3, 1, 4}, {0, 5, 0, 1},
                                            {0, 3, 1, 5}, {1, 4, 1, 4}, {1, 4, 1, 4}, {1, 2, 4, 1}, {1, 0, 1, 0},
                                            {3, 1, 3, 4}, {0, 5, 0, 1},
                                            {1, 0, 1, 4}, {0, 3, 0, 1}, {1, 4, 1, 4}, {0, 3, 0, 5},
                                            {5, 1, 5, 0}, {5, 5, 1, 0} };
bool placeHasRiver(int pl) { return pl == 0 || pl == 1 || pl == 4 || pl == 6 || pl == 8 || pl == 16 || pl == 18 || pl == 19 || pl == 20; }
bool placeOpen(int pl) { return pl == 5 || pl == 7 || (pl >= 9 && pl <= 12) || pl == 14 || pl == 15 || pl == 17; }   // big sky, few close trees
static const char* const PLACE_SHORT[NPLACE] = {"Riverbank", "Paved trail", "Hardwood grove", "The pines",
  "Maggie's", "Thompson Park", "Riverwalk", "Fort Drum edge", "Poors Island", "Downtown", "Midtown Towers",
  "Park overlook", "Sled hill", "Area 51", "Zoo New York", "Ambush Spot", "Ambush fishing", "Rest stop", "Fishing spot",
  "Trail spot", "River overlook"};   // for the tall Status page
bool youngPlace(int pl) { return pl == 0 || pl == 2 || pl == 3; }   // little ones stay close to home

uint16_t skyColor() {
  if (tint == 2) return C_NIGHT;
  uint16_t s = (tint == 1) ? C_SKYEVE : C_SKY;
  if (weather == 1 || weather == 3) s = mix565(C_SKYRAIN, s, tint == 1 ? 6 : 2);
  else if (weather == 4) s = C_SKYSNOW;
  else if (weather == 2) s = mix565(s, rgb(215, 220, 225), 9);
  return s;
}
uint16_t groundCol(int pl) {
  if (snapSnow) return C_SNOW;
  switch (pl) {
    case 0: case 4: return rgb(190, 170, 130);
    case 1: case 6: case 10: case 15: return C_PAVE;
    case 2: return C_TRAIL;
    case 5: case 7: case 11: case 12: return C_GRASS;
    case 8: case 17: case 18: case 19: return rgb(165, 160, 150);   // grey gravel
    case 9: case 14: return rgb(170, 95, 75);          // brick walks
    default: return rgb(120, 92, 62);
  }
}
void drawStoneWall(int x, int gy, int w) {
  cv.fillRect(x, gy - 16, w, 16, T(rgb(150, 150, 145)));
  for (int r = 0; r < 2; r++) cv.drawFastHLine(x, gy - 16 + r * 8, w, T(rgb(115, 115, 112)));
  for (int i = 0; i < w; i += 12) { cv.drawFastVLine(x + i + ((i / 12) % 2) * 6, gy - 16, 8, T(rgb(115, 115, 112))); cv.drawFastVLine(x + i + 3, gy - 8, 8, T(rgb(115, 115, 112))); }
  if (snapSnow) cv.fillRect(x, gy - 18, w, 3, T(C_SNOW));
}
void drawWaterTower(int x, int gy) {
  uint16_t c = T(rgb(170, 170, 160));
  cv.drawLine(x - 8, gy, x - 5, gy - 26, c); cv.drawLine(x + 8, gy, x + 5, gy - 26, c);
  cv.drawLine(x - 7, gy - 8, x + 7, gy - 16, c); cv.drawLine(x + 7, gy - 8, x - 7, gy - 16, c);
  cv.fillRoundRect(x - 10, gy - 40, 20, 15, 4, T(rgb(190, 190, 180)));
  cv.fillTriangle(x - 10, gy - 40, x + 10, gy - 40, x, gy - 47, T(rgb(150, 150, 145)));
}
void drawFence(int x0, int x1, int gy) {
  uint16_t c = T(rgb(150, 155, 160));
  for (int x = x0; x < x1; x += 14) cv.drawFastVLine(x, gy - 18, 18, T(rgb(110, 110, 115)));
  cv.drawFastHLine(x0, gy - 18, x1 - x0, c);
  for (int x = x0; x < x1; x += 4) { cv.drawLine(x, gy - 18, x + 4, gy - 10, c); cv.drawLine(x + 4, gy - 18, x, gy - 10, c); }
}
void drawHangar(int x, int gy) {
  cv.fillRect(x - 26, gy - 16, 52, 16, T(rgb(120, 125, 110)));
  cv.fillEllipse(x, gy - 16, 26, 9, T(rgb(105, 110, 95)));
  cv.fillRect(x - 8, gy - 12, 16, 12, T(rgb(70, 72, 65)));
}
void drawWindsock(int x, int gy, uint32_t t) {
  cv.drawFastVLine(x, gy - 30, 30, T(rgb(200, 200, 200)));
  int fl = (int)(sinf(t * 0.004f) * 2);
  for (int i = 0; i < 4; i++) cv.fillRect(x + 1 + i * 4, gy - 30 + fl * i / 3, 4, 5 - i / 2, T(i % 2 ? TFT_WHITE : C_ORANGE));
}
void drawRailing(int gy, int w) {
  uint16_t c = T(rgb(60, 60, 65));
  cv.drawFastHLine(0, gy - 12, w, c);
  cv.drawFastHLine(0, gy - 7, w, c);
  for (int x = 4; x < w; x += 16) cv.drawFastVLine(x, gy - 12, 12, c);
}
void drawCity(int fb, int w) {
  for (int i = 0; i < 9; i++) {
    uint32_t h = hsh(77, i);
    int bx = i * w / 9, bw = w / 9 - 2, bh = 10 + (int)(h % 16);
    cv.fillRect(bx, fb - bh, bw, bh, T(rgb(130, 125, 135)));
    if (tint == 2) for (int k = 0; k < 3; k++) cv.drawPixel(bx + 2 + k * 3, fb - bh + 4, C_GLOW);
  }
}

void drawPlace(int pl, float scrollF, uint32_t t) {
  int scroll = (int)scrollF;
  int w = SCW;
  cv.fillRect(0, ST, w, SB - ST, skyColor());
  int fb = (pl == 0 || pl == 4 || pl == 8 || pl == 16 || pl == 18 || pl == 20) ? G - 44 : (pl == 6 ? G - 40 : G - 30);   // far bank / tree line

  // sky: stars, moon, sun, clouds
  if (tint == 2 && weather != 1 && weather != 3 && weather != 4) {
    for (int i = 0; i < 12 + w / 30; i++) {
      int sx = (int)(hsh(i, 7) % (uint32_t)(w - 4)) + 2, sy = ST + 4 + (int)(hsh(i, 9) % imax(8, fb - ST - 40));
      if (((t / 400) + i) % 4 != 0) cv.drawPixel(sx, sy, TFT_WHITE);
    }
    cv.fillCircle(w - 27, ST + 20, 10, rgb(250, 240, 180));
    cv.fillCircle(w - 22, ST + 17, 9, C_NIGHT);
  } else if (tint < 2) {
    if (weather == 0 || weather == 5) {
      int sunY = (tint == 1) ? fb - 34 : ST + 18;
      cv.fillCircle(w - 23, sunY, 8, tint == 1 ? rgb(255, 120, 60) : C_GOLD);
      cv.drawCircle(w - 23, sunY, 10, tint == 1 ? rgb(255, 170, 110) : rgb(255, 240, 150));
    }
    int span = w + 65;
    int cx = (int)((t / 220 + 20) % span) - 40;
    uint16_t cc = (weather == 1 || weather == 3) ? rgb(150, 155, 170) : T(TFT_WHITE);
    drawCloud(cx, ST + 30, cc);
    drawCloud((cx + 90) % span - 30, ST + 14, (weather == 1 || weather == 3) ? rgb(120, 125, 140) : T(rgb(190, 225, 248)));
    if (weather == 1 || weather == 3) drawCloud((cx + 160) % span - 30, ST + 22, rgb(130, 135, 150));
  }
  if (weather == 5 && tint < 2) {                                    // rainbow after rain
    static const uint16_t tRB[5] = {rgb(230, 70, 60), rgb(240, 160, 50), rgb(240, 230, 80), rgb(90, 190, 90), rgb(80, 130, 230)};
    for (int i = 0; i < 5; i++) cv.drawEllipse(w / 2, fb, w / 3 - i * 3, (fb - ST) / 2 + 10 - i * 3, tRB[i]);
    cv.fillRect(0, fb, w, SB - fb, skyColor());
  }

  // far hills (Thompson Park: one big hill near the entrance)
  if (pl == 5 || (pl >= 9 && pl <= 12) || pl == 14 || pl == 15 || pl == 17) {
    drawPlaceFar(pl, fb, w, t);
  } else if (pl == 6) {
    drawCity(fb, w);
  } else {
    static const int tHILL[4][4] = {{-10, 40, 90, 24}, {50, 100, 150, 28}, {110, 160, 210, 24}, {170, 220, 270, 28}};
    for (int i = 0; i < 4; i++)
      if (tHILL[i][0] < w) cv.fillTriangle(tHILL[i][0], fb, tHILL[i][1], fb - tHILL[i][3], tHILL[i][2], fb, T(snapSnow ? C_SNOWS : C_HILL));
    if (pl == 4 || pl == 16 || pl == 18 || pl == 19 || pl == 20) drawPlaceFar(pl, fb, w, t);
  }

  if (!placeOpen(pl) && pl != 6) {
    for (int i = 0; i < 6; i++) {                                    // trees on the far side
      uint32_t h = hsh(sceneSeed, i);
      int tx = ((((i * 50 + (int)(h % 30) - scroll / 2) % 300) + 300) % 300) - 40;
      if (tx < -30 || tx > w + 30) continue;
      drawTree(PLACE_KINDS[pl][(h >> 8) % 4], tx, fb, 34 + (int)((h >> 12) % 14));
    }
  } else if (pl == 7) {
    drawHangar(w * 3 / 4, fb + 2);
    drawTree(0, 18, fb, 30); drawTree(5, 40, fb, 26);
  }

  uint16_t grass = T(snapSnow ? C_SNOW : (season == 2 ? rgb(130, 150, 60) : C_GRASS));
  if (placeHasRiver(pl)) {                                           // the Black River
    int ry = fb, rh = (pl == 0 || pl == 4 || pl == 8 || pl == 16 || pl == 18 || pl == 20) ? 24 : (pl == 6 ? 18 : 8);
    cv.fillRect(0, ry, w, rh, T(C_RIVER));
    int nStreak = (pl == 0 ? 6 : 3) + w / 80 + (pl == 4 ? 8 : 0);
    for (int i = 0; i < nStreak; i++) {
      int sx = (i * 47 + scroll / 3 + (int)(t / (pl == 4 ? 90 : 300))) % (w + 15) - 10;
      cv.drawFastHLine(sx, ry + 2 + (i * 5) % (rh - 3), pl == 4 ? 9 : 14, T(pl == 4 ? TFT_WHITE : C_RIVERL));
    }
    if (pl == 4) {                                                    // rapids: rocks with white water
      for (int i = 0; i < 4; i++) {
        int rx = ((i * 70 + (int)(hsh(sceneSeed, 60 + i) % 40)) % (w + 20)) - 10, rry = ry + 6 + (i % 2) * 9;
        cv.fillEllipse(rx, rry, 7, 3, T(rgb(90, 90, 95)));
        cv.drawFastHLine(rx - 9 + (int)((t / 80) % 3), rry - 3, 6, T(TFT_WHITE));
      }
    }
    if (snapSnow) { cv.fillRect(0, ry, w, 2, T(C_SNOWS)); cv.fillRect(0, ry + rh - 3, w, 3, T(rgb(220, 235, 245))); }
    cv.fillRect(0, ry + rh, w, G - 16 - ry - rh, grass);
    if ((pl == 8 || pl == 20) && !snapSnow) for (int i = 0; i < w / 10; i++) cv.drawLine(i * 10 + 3, ry + rh, i * 10 + 4 + (i % 3), ry + rh - 5, T(rgb(200, 175, 120)));   // marsh grass
    if (pl == 0) {
      uint32_t h = hsh(sceneSeed, 77);
      int hx = ((((int)(h % 200) - scroll / 2) % 260) + 260) % 260 - 40;
      if (!snapSnow && (h & 1)) drawHeron(hx, ry + rh - 2);
    }
  } else {
    uint16_t floorC = placeOpen(pl) ? grass : T(snapSnow ? C_SNOW : (pl == 2 ? rgb(95, 150, 70) : rgb(60, 110, 70)));
    cv.fillRect(0, fb, w, G - 16 - fb, floorC);
    if (!placeOpen(pl)) {
      for (int i = 0; i < 4; i++) {                                  // bigger trees, closer
        uint32_t h = hsh(sceneSeed, 40 + i);
        int tx = ((((i * 95 + (int)(h % 50) - (scroll * 3) / 4) % 380) + 380) % 380) - 60;
        if (tx < -40 || tx > w + 40) continue;
        drawTree(PLACE_KINDS[pl][(h >> 8) % 4], tx, G - 17, 62 + (int)((h >> 12) % 20));
      }
    }
  }
  if (!snapSnow) {
    int nTuft = w / 13;
    for (int i = 0; i < nTuft; i++) {
      int gx = (((i * 17 - scroll) % w) + w) % w;
      cv.drawLine(gx, G - 16, gx - 1, G - 19, grass);
      cv.drawLine(gx, G - 16, gx + 1, G - 19, grass);
    }
  }

  uint16_t ground = groundCol(pl);
  cv.fillRect(0, G - 16, w, SB - (G - 16), T(ground));
  if (SB - G > 6) cv.fillRect(0, G + 6, w, SB - G - 6, T(mix565(ground, snapSnow ? C_SNOWS : TFT_BLACK, snapSnow ? 8 : 3)));
  int nPeb = w / 17, span = w + 5;
  for (int i = 0; i < nPeb; i++) {
    uint32_t h = hsh(sceneSeed, 90 + i);
    int px = (((i * 19 + (int)(h % 11) - scroll) % span) + span) % span - 3;
    int py = G - 12 + (int)((h >> 5) % imax(4, imin(SB - G + 10, 24)));
    if (snapSnow)      { if (i % 3 == 0) cv.drawFastHLine(px, py, 5, T(C_SNOWS)); }
    else if (pl == 1 || pl == 6 || pl == 10 || pl == 15) { if (i % 2 == 0) cv.drawFastHLine(px, G - 2, 8, T(C_PALE)); }
    else if (pl == 9 || pl == 14) { cv.drawFastHLine(px, py, 6, T(rgb(140, 75, 60))); }
    else if (pl == 8 || pl == 17 || pl == 18) cv.fillRect(px, py, 2, 1, T(rgb(120, 115, 110)));
    else if (pl == 2 || season == 2) drawLeaf(px, py, T((h & 16) ? C_MAPLE2 : C_LEAF2));
    else if (pl == 3) cv.drawLine(px, py, px + 4, py - 1, T(C_TRUNKD));
    else if (pl == 5 || pl == 7 || pl == 11 || pl == 12) { if (i % 2) cv.drawLine(px, py, px, py - 3, T(C_TREE2)); }
    else              cv.fillCircle(px, py, 1 + (int)(h % 2), T(C_ROCK));
  }

  int w300 = 300;                                                    // things beside the trail
  if (pl == 1) {
    int bx = (((60 + (int)(sceneSeed % 60) - scroll) % w300) + w300) % w300 - 40;
    int lx = (((170 + (int)(sceneSeed % 40) - scroll) % w300) + w300) % w300 - 40;
    int sx = (((250 - scroll) % w300) + w300) % w300 - 40;
    drawBench(bx, G - 14); drawLamp(lx, G - 14); drawSign(sx, G - 14);
  } else if (pl == 0 || pl == 4) {
    if (pl == 4) drawPlaceNear(pl, scroll, w, t);
    int r1 = (((40 + (int)(sceneSeed % 50) - scroll) % w300) + w300) % w300 - 40;
    int r2 = (((190 + (int)(sceneSeed % 30) - scroll) % w300) + w300) % w300 - 40;
    drawRock(r1, G - 13, 9); drawRock(r2, G - 13, 6);
  } else if (pl == 5 || pl >= 8) {
    drawPlaceNear(pl, scroll, w, t);
  } else if (pl == 6) {
    drawRailing(G - 14, w);
    int bx = (((120 - scroll) % w300) + w300) % w300 - 40;
    drawBench(bx, G - 14);
  } else if (pl == 7) {
    drawFence(0, w, G - 14);
    drawWindsock(w - 30, G - 30, t);
  }
}

void drawFireflies(uint32_t t) {
  for (int i = 0; i < 6; i++) {
    if (((t / 160) + i * 3) % 7 < 3) continue;
    int fx = (int)(hsh(i, 3) % (uint32_t)imax(20, SCW - 10)) + 5 + (int)(sinf(t * 0.001f + i) * 6);
    int fy = G - 40 + (int)(sinf(t * 0.0013f + i * 1.7f) * 14);
    cv.fillRect(fx, fy, 2, 2, C_GLOW);
  }
}
// rain, snow, fog, storm flashes: drawn over the scene
void drawWeather(uint32_t t) {
  int w = SCW;
  if (weather == 1 || weather == 3) {
    for (int i = 0; i < 26 + w / 12; i++) {
      int rx = (i * 29 + (int)(t / 6)) % w, ry = ST + (i * 37 + (int)(t / 3)) % imax(20, SB - ST);
      cv.drawLine(rx, ry, rx - 2, ry + 5, rgb(200, 215, 240));
    }
    if (weather == 3 && (t % 9000) < 120) cv.fillRect(0, ST, w, (SB - ST) / 3, rgb(240, 240, 255));
  } else if (weather == 4) {
    for (int i = 0; i < 30 + w / 10; i++) {
      int sx = (int)((hsh(i, 21) % (uint32_t)w) + (int)(sinf(t * 0.002f + i) * 4)) % w;
      int sy = ST + (int)((t / 30 + hsh(i, 23)) % (uint32_t)imax(20, SB - ST));
      if (i % 4 == 0) cv.fillRect(sx, sy, 2, 2, C_SNOW); else cv.drawPixel(sx, sy, C_SNOW);
    }
  }   // fog: just the pale hazy sky (no drifting bars)
}

// ---------------------------------------------------------------- the winter den
void drawTreasureIcon(int id, int x, int y) {
  switch (id) {
    case 0: cv.fillCircle(x, y, 3, TFT_WHITE); cv.drawPixel(x - 1, y - 1, TFT_LIGHTGREY); break;           // golf ball
    case 1: cv.fillCircle(x, y, 3, C_RED); cv.fillRect(x - 3, y - 4, 7, 3, TFT_WHITE); break;              // bobber
    case 2: cv.fillRoundRect(x - 3, y - 3, 6, 7, 2, rgb(80, 120, 200)); cv.fillCircle(x + 3, y - 1, 2, rgb(80, 120, 200)); break; // mitten
    case 3: cv.fillCircle(x, y, 3, rgb(200, 200, 205)); cv.drawCircle(x, y, 3, rgb(150, 150, 155)); break; // bottle cap
    case 4: cv.drawLine(x - 3, y + 3, x + 3, y - 3, C_JAY); cv.drawLine(x - 2, y + 3, x + 3, y - 2, rgb(40, 80, 170)); break; // jay feather
    case 5: cv.fillCircle(x, y, 3, rgb(220, 200, 160)); cv.drawCircle(x, y, 2, rgb(160, 130, 90)); break;  // snail shell
    case 6: cv.fillEllipse(x, y, 3, 2, rgb(180, 190, 210)); cv.drawPixel(x - 1, y - 1, TFT_WHITE); break;  // shiny pebble
    case 7: cv.fillCircle(x, y, 3, rgb(210, 230, 60)); cv.drawLine(x - 2, y - 2, x + 2, y + 2, TFT_WHITE); break; // tennis ball
    case 8: cv.fillRect(x - 1, y - 4, 3, 6, rgb(230, 80, 120)); cv.fillRect(x - 1, y + 1, 5, 2, rgb(230, 80, 120)); break; // sock
    case 9: drawLeaf(x, y, C_MAPLE2); break;
    case 10: cv.fillEllipse(x, y, 2, 4, rgb(140, 95, 50)); break;
    default: cv.fillEllipse(x, y, 2, 3, rgb(140, 200, 230)); break;                                         // robin's egg
  }
}
void drawDen(uint32_t t, int stashNuts, int cozy) {
  int w = SCW;
  cv.fillRect(0, ST, w, SB - ST, rgb(70, 45, 28));
  for (int r = 150; r > 40; r -= 14) cv.drawEllipse(w / 2, (ST + SB) / 2, r, r * 6 / 10, rgb(85, 56, 34));
  cv.fillEllipse(w / 2, (ST + SB) / 2 + 4, w / 2 - 12, (SB - ST) / 2 - 8, rgb(95, 62, 38));
  // window with the snowy trail outside
  int wx = w - 40, wy = ST + 26, wr = 18;
  cv.fillCircle(wx, wy, wr + 3, rgb(50, 32, 20));
  cv.fillCircle(wx, wy, wr, tint == 2 ? C_NIGHT : rgb(185, 205, 225));
  uint16_t outside = snowGround ? C_SNOW : (tint == 2 ? rgb(30, 60, 40) : C_GRASS);
  for (int y = wy + 8; y <= wy + wr; y++) { int dy = y - wy, hw = (int)sqrtf((float)(wr * wr - dy * dy)); cv.drawFastHLine(wx - hw, y, hw * 2 + 1, outside); }
  cv.fillTriangle(wx - 8, wy + 8, wx - 13, wy + 8, wx - 10, wy - 6, rgb(60, 100, 90));
  cv.fillTriangle(wx + 9, wy + 9, wx + 4, wy + 9, wx + 6, wy - 2, rgb(60, 100, 90));
  if (snowGround && (weather == 4 || weather == 0))
    for (int i = 0; i < 12; i++) {
      int x = wx - wr + (int)(hsh(i, 13) % (wr * 2)), y = wy - wr + (int)((t / 40 + hsh(i, 15)) % (wr * 2));
      if ((x - wx) * (x - wx) + (y - wy) * (y - wy) < (wr - 2) * (wr - 2)) cv.drawPixel(x, y, TFT_WHITE);
    }
  cv.drawCircle(wx, wy, wr, rgb(110, 75, 45));
  if (tint >= 1) {                                       // the lamp: on at dusk, little ones come home
    int lx = w / 2 + 26, ly = ST + 50;
    int fl = (int)((t / 120) % 3);
    cv.fillCircle(lx, ly - 6, 9 + fl, mix565(rgb(95, 62, 38), C_GLOW, 5));
    cv.fillRect(lx - 3, ly, 7, 8, rgb(200, 190, 170));
    cv.fillTriangle(lx - 2, ly, lx + 3, ly, lx, ly - 6 - fl, C_GOLD);
    cv.fillRect(lx - 6, ly + 8, 13, 2, rgb(120, 80, 45));
  }
  // shelf of nest treasures (heirlooms)
  int sy = ST + 52, sx0 = 10;
  cv.fillRect(sx0 - 4, sy + 4, imin(w / 2, 110), 3, rgb(120, 80, 45));
  int k = 0;
  for (int i = 0; i < NNEST && k < 9; i++) if ((fam.nestTreasure >> i) & 1) { drawTreasureIcon(i, sx0 + 4 + k * 11, sy); k++; }
  // leaf bed: grows with the cozy meter
  int bedW = 44 + cozy / 3;
  cv.fillEllipse(w / 2 - 6, SB - 14, bedW, 12, rgb(150, 95, 45));
  for (int i = 0; i < 18 + cozy / 5; i++) {
    uint32_t h = hsh(i, 31);
    cv.fillEllipse(w / 2 - 6 - bedW + 8 + (int)(h % (uint32_t)(bedW * 2 - 16)), SB - 20 + (int)((h >> 8) % 12), 4, 2,
                   (h & 2) ? rgb(200, 110, 40) : (h & 4) ? rgb(170, 80, 35) : rgb(215, 160, 60));
  }
  // nut stash in the corner: size shows how many nuts are saved
  int pile = imin(stashNuts, 20);
  for (int i = 0; i < pile; i++) {
    int row = (i < 6) ? 0 : (i < 11) ? 1 : (i < 15) ? 2 : 3;
    int idx = (row == 0) ? i : (row == 1) ? i - 6 : (row == 2) ? i - 11 : i - 15;
    int x = 14 + idx * 7 + row * 3, y = SB - 10 - row * 6;
    cv.fillCircle(x, y, 3, C_NUT); cv.fillRect(x - 3, y - 4, 7, 2, C_CAP);
  }
}

// ============================================================ ART: SKY
// helicopters face right when dir = 1
int MX(int x, int dx, int dir) { return x + dir * dx; }
void hLine(int x, int dx0, int dx1, int y, int dir, uint16_t c) { int a = MX(x, dx0, dir), b = MX(x, dx1, dir); cv.drawFastHLine(imin(a, b), y, abs(b - a) + 1, c); }
void hRect(int x, int dx, int y, int w, int h, int dir, uint16_t c) { int a = MX(x, dx, dir), b = MX(x, dx + w - 1, dir); cv.fillRect(imin(a, b), y, abs(b - a) + 1, h, c); }
void navLights(int x, int y, int dir, uint32_t t) {
  if ((t / 400) % 2) cv.fillRect(MX(x, -14, dir), y, 2, 2, C_RED);
  else cv.fillRect(MX(x, 10, dir), y + 2, 2, 2, TFT_WHITE);
}
void drawApache(int x, int y, int dir, uint32_t t) {
  if (tint == 2 && heliNight) { navLights(x, y, dir, t); return; }
  uint16_t b = rgb(70, 80, 60), d = rgb(45, 52, 40);
  hRect(x, -4, y, 22, 6, dir, b);                                     // body
  hRect(x, 18, y + 1, 4, 4, dir, b); hRect(x, 22, y + 2, 2, 2, dir, d); // nose + sensor turret
  hRect(x, 9, y - 1, 10, 3, dir, rgb(140, 170, 190));                  // two-seat canopy
  hRect(x, -20, y + 1, 17, 3, dir, b); hRect(x, -22, y - 3, 3, 7, dir, d);   // tail boom + fin
  hRect(x, 1, y + 6, 12, 2, dir, d);                                   // stub wings
  hRect(x, 1, y + 8, 4, 3, dir, rgb(90, 95, 80));                      // rocket pod
  hRect(x, 8, y + 8, 5, 2, dir, rgb(110, 110, 100));                   // Hellfires
  hLine(x, -2, 20, y + 13, dir, d);                                    // wheels line
  cv.drawFastVLine(MX(x, 6, dir), y - 5, 5, d);                        // rotor mast
  cv.fillCircle(MX(x, 6, dir), y - 6, 2, d);                           // Longbow radar dome
  int r = (t / 50) % 2 ? 16 : 11;
  hLine(x, 6 - r, 6 + r, y - 4, dir, rgb(30, 30, 30));
}
void drawBlackHawk(int x, int y, int dir, uint32_t t) {
  if (tint == 2 && heliNight) { navLights(x, y, dir, t); return; }
  uint16_t b = rgb(60, 70, 58), d = rgb(40, 46, 38);
  hRect(x, -6, y, 26, 8, dir, b); hRect(x, 16, y + 2, 5, 5, dir, b);
  hRect(x, 12, y + 1, 6, 3, dir, rgb(140, 170, 190)); hRect(x, 2, y + 2, 5, 4, dir, d);  // window + door
  hRect(x, -24, y + 2, 19, 3, dir, b); hRect(x, -26, y - 2, 3, 7, dir, d);
  hLine(x, -4, 18, y + 10, dir, d);
  cv.drawFastVLine(MX(x, 5, dir), y - 3, 3, d);
  int r = (t / 50) % 2 ? 18 : 13;
  hLine(x, 5 - r, 5 + r, y - 3, dir, rgb(30, 30, 30));
}
void drawChinook(int x, int y, int dir, uint32_t t, bool load) {
  if (tint == 2 && heliNight) { navLights(x, y, dir, t); return; }
  uint16_t b = rgb(85, 92, 72), d = rgb(52, 58, 44);
  hRect(x, -20, y, 44, 10, dir, b);
  hRect(x, 14, y - 5, 9, 7, dir, b); hRect(x, -21, y - 6, 9, 8, dir, b);
  hRect(x, 20, y + 2, 6, 3, dir, rgb(150, 175, 195));
  for (int i = 0; i < 4; i++) hRect(x, -8 + i * 5, y + 3, 3, 3, dir, rgb(150, 170, 185));
  hLine(x, -12, 18, y + 11, dir, d);
  int r = (t / 60) % 2 ? 17 : 12;
  hLine(x, -16 - r, -16 + r, y - 8, dir, rgb(30, 30, 30));
  hLine(x, 18 - r, 18 + r, y - 7, dir, rgb(30, 30, 30));
  if (load) { cv.drawLine(MX(x, 0, dir), y + 10, MX(x, 0, dir), y + 22, d); cv.fillRect(MX(x, 0, dir) - 6, y + 22, 12, 8, rgb(110, 90, 60)); }
}
void drawFalcon(int x, int y, uint32_t t) {
  uint16_t c = rgb(90, 95, 110);
  int f = (t / 160) % 2;
  cv.fillEllipse(x, y, 5, 2, c);
  cv.drawLine(x - 2, y, x - 9, y - 3 + f * 5, c); cv.drawLine(x + 2, y, x + 9, y - 3 + f * 5, c);
  cv.drawPixel(x + 5, y - 1, C_GOLD);
}
void drawEagle(int x, int y, uint32_t t) {
  uint16_t c = rgb(70, 45, 25);
  int f = (t / 220) % 2;
  cv.fillEllipse(x, y, 7, 3, c);
  cv.fillTriangle(x - 4, y, x - 16, y - 4 + f * 6, x - 4, y + 2, c);
  cv.fillTriangle(x + 4, y, x + 16, y - 4 + f * 6, x + 4, y + 2, c);
  cv.fillCircle(x + 8, y - 1, 3, TFT_WHITE); cv.drawPixel(x + 11, y - 1, C_GOLD);
  cv.fillRect(x - 10, y - 1, 3, 3, TFT_WHITE);
}

// ============================================================ ART: PEOPLE
// outfits for Squirrel Hunter XP: 0 black shirt, 1 grey zip hoodie (+gloves), 2 black jacket (+gloves)
// hat: 0 orange squirrel hat over the beanie, 1 just the black beanie
const uint16_t SH_SKIN = rgb(205, 150, 110), SH_SHADE = rgb(230, 60, 30), SH_SHIRT = rgb(25, 25, 28);
const uint16_t SH_PANT = rgb(195, 170, 125), SH_BOOT = rgb(30, 30, 30), SH_BEARD = rgb(55, 45, 40);
const uint16_t SH_HAT = rgb(240, 140, 40), SH_HOOD = rgb(128, 128, 132);   // SH_HOOD = his gray sweater (official look, 12/10)
// his goatee: mostly black (about 80-85%) with grey mixed in, the same pixels every frame
void beardPx(int x, int y, int i) {
  bool grey = (hsh(i * 7 + 3, 911) % 100) < 18;
  cv.drawPixel(x, y, grey ? rgb(165, 162, 158) : rgb(22, 20, 20));
}
void shxpFace(int x, int y) {                // y = top of the face
  cv.fillRect(x - 5, y, 11, 9, SH_SKIN);
  cv.fillRect(x - 6, y + 1, 13, 3, SH_SHADE); cv.drawFastHLine(x - 5, y + 1, 4, rgb(255, 190, 90));   // orange-red mirrored shades
  cv.drawFastHLine(x - 6, y + 2, 1, rgb(20, 20, 20)); cv.drawFastHLine(x + 6, y + 2, 1, rgb(20, 20, 20));
  int i = 0;
  for (int dx = -3; dx <= 3; dx++) beardPx(x + dx, y + 5, i++);                    // mustache
  beardPx(x - 3, y + 6, i++); beardPx(x + 3, y + 6, i++);                           // down the sides of the mouth
  cv.drawFastHLine(x - 1, y + 6, 3, rgb(150, 85, 70));                              // mouth
  for (int dx = -3; dx <= 3; dx++) beardPx(x + dx, y + 7, i++);                    // goatee
  for (int dx = -2; dx <= 2; dx++) beardPx(x + dx, y + 8, i++);
  for (int dx = -1; dx <= 1; dx++) beardPx(x + dx, y + 9, i++);
  for (int k = 0; k < 3; k++) { cv.drawPixel(x - 5, y + 5 + k, mix565(SH_SKIN, rgb(40, 35, 32), 7)); cv.drawPixel(x + 5, y + 5 + k, mix565(SH_SKIN, rgb(40, 35, 32), 7)); }   // jaw stubble
}
void shxpHead(int x, int y, int hat, int outfit) {   // y = top of hat
  if (hat == 0) {
    cv.fillRoundRect(x - 6, y + 4, 13, 4, 2, rgb(30, 30, 32));                    // beanie edge underneath
    cv.fillTriangle(x - 6, y + 3, x - 4, y - 2, x - 2, y + 2, SH_HAT); cv.fillTriangle(x + 2, y + 2, x + 4, y - 2, x + 6, y + 3, SH_HAT);
    cv.drawPixel(x - 4, y, rgb(240, 180, 200)); cv.drawPixel(x + 4, y, rgb(240, 180, 200));    // pink inside the ears
    cv.fillRoundRect(x - 6, y + 1, 13, 6, 3, SH_HAT); cv.fillRect(x - 2, y + 2, 5, 3, rgb(250, 235, 210));   // the face badge
    shxpFace(x, y + 7);
    cv.fillRect(x - 7, y + 7, 2, 10, SH_HAT); cv.fillRect(x + 6, y + 7, 2, 10, SH_HAT);
    cv.fillCircle(x - 6, y + 18, 2, SH_HAT); cv.fillCircle(x + 7, y + 18, 2, SH_HAT);
  } else {
    cv.fillRoundRect(x - 6, y + 2, 13, 6, 3, rgb(30, 30, 32));
    shxpFace(x, y + 7);
  }
}
// Portraits of Squirrel Hunter XP for the About page (official look, 12/10). Each is 16 x 20 pixels times sc.
// "Today": orange squirrel hat (pink ears, face badge, side flaps with pompoms), red-orange mirrored shades,
// black-and-grey goatee, black long-sleeve.
void shxpPortrait(int x, int y, int sc) {   // x,y = top-left
  static const char* const tROW[20] = {
    "...OO......OO...", "...OpO....OpO...", "...OOOOOOOOOO...", "..OOOOWWWWOOOO..",
    "..OOOOWWWWOOOO..", "..OsSSSSSSSSsO..", "..OtGGGGtGGGGtO.", "..OtGggGtGggGtO.",
    "..OSSSSSSSSSSO..", "..OSSSSssSSSSO..", "..OsBBBBBBBBsO..", "..OsBSMMMMSBsO..",
    "..PPBBBBBBBBPP..", "..PP.BBBBBB.PP..", "......SSSS......", "...KKKKSSKKKK...",
    ".KKKKKKKKKKKKKK.", "KKKKKKKKKKKKKKKK", "KKKKKkKKKKkKKKKK", "KKKKKKKKKKKKKKKK"};
  int bi = 0;
  for (int r = 0; r < 20; r++)
    for (int c = 0; c < 16; c++) {
      char k = tROW[r][c];
      if (k == '.') continue;
      uint16_t col;
      switch (k) {
        case 'O': col = SH_HAT; break;                     // orange squirrel hat
        case 'p': col = rgb(240, 180, 200); break;         // pink inside the ears
        case 'P': col = rgb(255, 160, 50); break;          // pompoms
        case 'W': col = rgb(250, 235, 210); break;         // the face badge
        case 'S': col = SH_SKIN; break;
        case 's': col = mix565(SH_SKIN, rgb(90, 60, 45), 5); break;
        case 'G': col = SH_SHADE; break;                   // orange-red mirrored lenses
        case 'g': col = rgb(255, 200, 90); break;
        case 't': col = rgb(20, 20, 20); break;            // frames
        case 'M': col = rgb(150, 85, 70); break;
        case 'K': col = rgb(25, 25, 28); break;            // black long-sleeve
        case 'k': col = rgb(50, 50, 56); break;
        default:  col = ((hsh(bi++ * 7 + 3, 911) % 100) < 18) ? rgb(165, 162, 158) : rgb(22, 20, 20); break;   // beard: ~82% black, the rest grey
      }
      cv.fillRect(x + c * sc, y + r * sc, sc, sc, col);
    }
}
// "Army days": Staff Sergeant, 10th Mountain, in the green Woodland (M81) uniform (his era: M81 and DCU,
// never OCP) with the flag behind him: stripes slant down to the right, the blue field (8 stars, 3/2/2/1)
// beside his head, nothing above his head but blue.
void shxpArmyPortrait(int x, int y, int sc) {
  static const char* const tROW[20] = {
    "................", "................", "......HHHH......", ".....HHHHHH.....",
    ".....HSSSSH.....", ".....SeSSeS.....", ".....SSSSSS.....", ".....sSssSs.....",
    ".....SSMMSS.....", "......sSSs......", ".......SS.......", "....WWWWWWWW....",
    "...WWWrWWrWWW...", "..WWWWWWWWWWWW..", ".PPWWWWWWWWWWWW.", ".PPWWWWWWWWWWWW.",
    "WWWWNNNNWWWWWWWW", "WWWWWWWWWWWWWWWW", "WWWWWWWWWWWWWWWW", "WWWWWWWWWWWWWWWW"};
  static const uint16_t M81[4] = {rgb(196, 182, 140), rgb(84, 102, 60), rgb(110, 84, 58), rgb(32, 32, 28)};
  for (int r = 0; r < 20; r++)
    for (int c = 0; c < 16; c++) {
      char k = tROW[r][c];
      uint16_t col;
      if (k == '.') {
        if (c < 11 && r < 9) {                             // the blue field, with the stars beside his head
          col = rgb(30, 45, 100);
          bool star = (r == 1 && (c == 0 || c == 2 || c == 4)) || (r == 3 && (c == 1 || c == 3)) ||
                      (r == 5 && (c == 0 || c == 2)) || (r == 7 && c == 1);
          if (star) col = rgb(245, 245, 250);
        } else {
          int band = (int)floorf((r - c * 0.35f) / 1.5f);  // stripes slant down to the right
          col = (band & 1) ? rgb(240, 236, 228) : rgb(180, 35, 50);
        }
      } else switch (k) {
        case 'H': col = rgb(35, 28, 24); break;            // short dark hair
        case 'S': col = SH_SKIN; break;
        case 's': col = mix565(SH_SKIN, rgb(90, 60, 45), 5); break;
        case 'e': col = rgb(40, 30, 25); break;
        case 'M': col = rgb(150, 85, 70); break;
        case 'r': col = rgb(20, 20, 20); break;            // SSG rank, pinned on the collar
        case 'P': col = rgb(120, 115, 80); break;          // subdued 10th Mountain patch
        case 'N': col = rgb(80, 85, 55); break;            // OD name tape
        default:  col = M81[hsh(r * 31 + c * 7 + (r / 2) * 3, 77) % 4]; break;   // Woodland blotches
      }
      cv.fillRect(x + c * sc, y + r * sc, sc, sc, col);
    }
}
// At home in VR (official look, 12/10): sitting in his black gaming chair with the orange stripe,
// Pimax headset (green light) over the squirrel hat, hand on the cyclic. g = the floor.
void drawShxpVR(int x, int g, uint32_t t) {
  uint16_t blk = rgb(22, 22, 24);
  cv.fillRoundRect(x - 15, g - 40, 8, 30, 2, blk); cv.drawFastVLine(x - 12, g - 37, 24, C_ORANGE);   // chair back
  cv.fillRect(x - 15, g - 13, 22, 4, blk); cv.drawFastHLine(x - 14, g - 12, 20, C_ORANGE);           // seat
  cv.drawFastVLine(x - 5, g - 9, 7, rgb(70, 70, 75)); cv.drawFastHLine(x - 12, g - 2, 15, rgb(70, 70, 75));   // stem + base
  cv.fillRoundRect(x - 8, g - 31, 11, 19, 3, SH_SHIRT);                                              // black long-sleeve
  cv.fillRect(x + 1, g - 14, 10, 4, SH_PANT); cv.fillRect(x + 8, g - 12, 4, 10, SH_PANT);            // tan pants
  cv.fillRect(x + 7, g - 3, 7, 3, SH_BOOT);
  shxpHead(x - 3, g - 49, 0, 0);                                                                     // squirrel hat
  cv.fillRect(x - 6, g - 42, 11, 4, blk);                                                            // the Pimax headset
  cv.drawFastVLine(x + 5, g - 42, 4, ((t / 500) % 2) ? rgb(60, 255, 120) : rgb(30, 160, 80));       // its green light
  cv.drawLine(x + 12, g - 1, x + 12, g - 18, rgb(40, 40, 44));                                       // the cyclic
  cv.drawLine(x - 1, g - 27, x + 11, g - 19, SH_SHIRT); cv.drawLine(x - 1, g - 26, x + 11, g - 18, SH_SHIRT);   // arm
  cv.fillRect(x + 10, g - 20, 3, 3, SH_SKIN); cv.drawPixel(x + 12, g - 21, C_RED);                  // hand + trigger button
}
uint16_t outfitCol(int outfit) { return outfit == 1 ? SH_HOOD : SH_SHIRT; }
void shxpWalk(int x, int g, int ph, int hat, int outfit) {
  shxpHead(x, g - 46, hat, outfit);
  uint16_t top = outfitCol(outfit), hand = outfit ? C_DARK : SH_SKIN;
  cv.fillRoundRect(x - 6, g - 29, 13, 15, 3, top);
  if (outfit == 1) cv.drawFastVLine(x, g - 27, 12, rgb(65, 72, 80));
  if (outfit == 2) cv.drawFastVLine(x, g - 27, 12, rgb(60, 60, 64));
  cv.fillRect(x - 8, g - 28, 3, 12, top); cv.fillRect(x + 6, g - 28, 3, 12, top);
  cv.fillRect(x - 8, g - 27, 3, 3, rgb(160, 140, 100));                      // 10th Mountain patch (subdued)
  cv.fillRect(x - 8, g - 17, 3, 2, hand); cv.fillRect(x + 6, g - 17, 3, 2, hand);
  int a = ph ? 2 : -2;
  cv.fillRect(x - 5 + a, g - 14, 5, 11, SH_PANT); cv.fillRect(x + 1 - a, g - 14, 5, 11, SH_PANT);
  cv.drawFastVLine(x - 3 + a, g - 10, 4, rgb(150, 130, 95)); cv.drawFastVLine(x + 3 - a, g - 10, 4, rgb(150, 130, 95));
  cv.fillRect(x - 6 + a, g - 3, 6, 3, SH_BOOT); cv.fillRect(x + 1 - a, g - 3, 6, 3, SH_BOOT);
}
// Chestnut (official look 12/10): gray plush, big bushy GRAY tail, brown face with a small dark nose
// (NO white nose), white fur on his chest only, clothespin "antlers" on his ears. Faces forward.
void drawChestnut(int x, int y) {
  uint16_t gr = rgb(140, 140, 145), grl = rgb(185, 185, 190), br = rgb(150, 95, 60), wh = rgb(235, 232, 225);
  cv.fillCircle(x - 6, y - 3, 4, grl); cv.fillCircle(x - 7, y - 7, 3, grl); cv.drawPixel(x - 8, y - 4, gr);   // bushy gray tail
  cv.fillRoundRect(x - 3, y - 4, 7, 8, 2, gr); cv.fillRect(x - 1, y - 3, 3, 4, wh);                            // white chest
  cv.fillCircle(x + 1, y - 7, 3, gr); cv.fillRect(x, y - 8, 4, 3, br);                                         // brown face
  cv.drawPixel(x + 4, y - 7, C_DARK);                                                                          // small dark nose
  cv.drawPixel(x + 2, y - 8, C_DARK);                                                                          // eye
  cv.fillTriangle(x - 1, y - 9, x, y - 12, x + 1, y - 9, gr); cv.fillTriangle(x + 2, y - 9, x + 3, y - 12, x + 4, y - 9, gr);
  cv.drawLine(x, y - 12, x - 1, y - 15, rgb(170, 120, 70)); cv.drawLine(x + 3, y - 12, x + 4, y - 15, rgb(170, 120, 70));   // clothespin antlers
}
void drawHazelnut(int x, int y) {            // red squirrel, long spiky red ear tufts, white chin
  uint16_t r1 = rgb(200, 80, 35), r2 = rgb(230, 110, 50), f = rgb(150, 90, 60);
  cv.fillCircle(x - 6, y - 2, 4, r1);
  cv.fillRoundRect(x - 3, y - 4, 7, 8, 2, r2);
  cv.fillCircle(x + 1, y - 7, 3, f); cv.fillRect(x, y - 5, 3, 2, rgb(240, 235, 225));
  for (int i = -2; i <= 3; i += 2) cv.drawLine(x + i, y - 9, x + i + (i > 0 ? 1 : -1), y - 13, (i % 4 == 0) ? r1 : r2);
  cv.drawPixel(x + 2, y - 8, C_DARK);
}
void drawEbike(int x, int g, int dir) {
  uint16_t fr = rgb(25, 25, 25);
  cv.drawCircle(MX(x, -14, dir), g - 8, 8, fr); cv.drawCircle(MX(x, -14, dir), g - 8, 7, fr);
  cv.drawCircle(MX(x, 16, dir), g - 8, 8, fr); cv.drawCircle(MX(x, 16, dir), g - 8, 7, fr);
  cv.drawLine(MX(x, -14, dir), g - 8, MX(x, 0, dir), g - 10, fr); cv.drawLine(MX(x, 0, dir), g - 10, MX(x, 16, dir), g - 8, fr);
  cv.drawLine(MX(x, -4, dir), g - 22, MX(x, 0, dir), g - 10, fr);
  cv.drawLine(MX(x, -4, dir), g - 22, MX(x, 12, dir), g - 21, fr); cv.drawLine(MX(x, 12, dir), g - 21, MX(x, 16, dir), g - 8, fr);
  hRect(x, -1, g - 17, 8, 6, dir, rgb(60, 60, 65));                    // battery
  // rear rack (official look 12/10): black basket under netting, blue/yellow bag under it, red taillight
  hRect(x, -24, g - 28, 10, 7, dir, rgb(20, 20, 22));
  for (int i = 0; i < 4; i++) cv.drawLine(MX(x, -24 + i * 3, dir), g - 28, MX(x, -21 + i * 3, dir), g - 22, rgb(70, 70, 75));
  hRect(x, -24, g - 21, 10, 3, dir, rgb(40, 80, 170));
  cv.drawPixel(MX(x, -22, dir), g - 20, C_GOLD); cv.drawPixel(MX(x, -18, dir), g - 20, C_GOLD); cv.drawPixel(MX(x, -15, dir), g - 20, C_GOLD);
  cv.fillRect(MX(x, -26, dir) - 1, g - 21, 2, 2, C_RED);
  cv.drawLine(MX(x, 12, dir), g - 21, MX(x, 11, dir), g - 27, fr); hLine(x, 8, 14, g - 27, dir, fr);   // bars
  // front rack (his photos): black bag with a red tag under the rack, the JBL camo speaker lying across
  // under a black cargo net, the two SKLZ balls (black, yellow specks). Chestnut sits up front, facing forward.
  hRect(x, 15, g - 21, 10, 1, dir, fr);
  hRect(x, 15, g - 20, 8, 3, dir, rgb(20, 20, 22)); cv.drawPixel(MX(x, 22, dir), g - 19, C_RED);
  hRect(x, 13, g - 24, 6, 3, dir, rgb(70, 85, 55)); cv.drawPixel(MX(x, 14, dir), g - 23, rgb(40, 50, 30)); cv.drawPixel(MX(x, 17, dir), g - 23, rgb(110, 100, 70));
  cv.drawLine(MX(x, 13, dir), g - 24, MX(x, 19, dir), g - 22, rgb(70, 70, 75));
  cv.fillCircle(MX(x, 20, dir), g - 23, 1, rgb(25, 25, 25)); cv.drawPixel(MX(x, 20, dir), g - 23, C_GOLD);
  // Insta360 on a thick black stick, up to the rider's eye level
  hRect(x, 15, g - 49, 2, 23, dir, fr);
  hRect(x, 14, g - 54, 4, 6, dir, rgb(15, 15, 15)); cv.drawPixel(MX(x, 15, dir), g - 52, rgb(120, 160, 200));
}
void drawShxpBike(int x, int g, int dir, int hat, int outfit, int basket, uint32_t t) {
  drawEbike(x, g, dir);
  if (basket == 0 || basket == 1) drawChestnut(MX(x, 23, dir), g - 23);
  if (basket == 1) drawHazelnut(MX(x, 18, dir), g - 25);
  hRect(x, -3, g - 24, 6, 3, dir, rgb(40, 40, 40));
  shxpHead(MX(x, 4, dir), g - 56, hat, outfit);
  uint16_t top = outfitCol(outfit), hand = outfit ? C_DARK : SH_SKIN;
  hRect(x, -2, g - 38, 12, 15, dir, top);
  cv.drawLine(MX(x, 8, dir), g - 34, MX(x, 13, dir), g - 27, top); cv.drawLine(MX(x, 9, dir), g - 34, MX(x, 14, dir), g - 27, top);
  cv.fillRect(MX(x, 13, dir) - 1, g - 28, 2, 2, hand);
  hRect(x, 0, g - 36, 3, 3, dir, rgb(160, 140, 100)); cv.drawPixel(MX(x, 1, dir), g - 35, rgb(70, 60, 40));   // 10th Mountain patch (subdued)
  if (tint == 2) {                                         // night riding: headlight and taillight
    cv.fillCircle(MX(x, 24, dir), g - 24, 2, rgb(255, 250, 200));
    for (int i = 0; i < 3; i++) cv.drawLine(MX(x, 26, dir), g - 24, MX(x, 46 + i * 4, dir), g - 18 + i * 4, rgb(120, 115, 80));
    cv.fillRect(MX(x, -26, dir) - 1, g - 22, 2, 3, ((t / 300) % 2) ? C_RED : rgb(120, 20, 20));
  }
  int ph = (t / 150) % 2;
  hRect(x, -3, g - 25, 12, 5, dir, SH_PANT); hRect(x, 6, g - 22 + ph, 4, 9, dir, SH_PANT); hRect(x, 5, g - 13 + ph, 6, 3, dir, SH_BOOT);
}
void drawJogger(int x, int g, int ph, uint16_t shirt) {
  cv.fillCircle(x, g - 30, 4, rgb(220, 170, 130));
  cv.fillRect(x - 3, g - 26, 7, 11, shirt);
  int a = ph ? 3 : -3;
  cv.drawLine(x, g - 15, x + a, g - 2, rgb(60, 60, 80)); cv.drawLine(x, g - 15, x - a, g - 2, rgb(60, 60, 80));
  cv.drawLine(x, g - 24, x - a, g - 18, rgb(220, 170, 130)); cv.drawLine(x, g - 24, x + a, g - 18, rgb(220, 170, 130));
}
void drawSoldier(int x, int g, int ph, bool winter) {   // PT gear
  uint16_t sk = rgb(200, 150, 115);
  if (winter) cv.fillRoundRect(x - 3, g - 35, 7, 4, 2, rgb(25, 25, 28)); else cv.fillRect(x - 3, g - 35, 7, 2, rgb(70, 50, 40));
  cv.fillCircle(x, g - 30, 4, sk);
  cv.fillRect(x - 3, g - 26, 7, 11, rgb(25, 25, 28));
  int a = ph ? 3 : -3;
  uint16_t leg = winter ? rgb(25, 25, 28) : sk;
  if (!winter) { cv.fillRect(x - 3, g - 15, 7, 4, rgb(25, 25, 28)); cv.drawFastHLine(x - 3, g - 13, 7, C_GOLD); }
  cv.drawLine(x - 1, g - 11, x + a, g - 2, leg); cv.drawLine(x + 1, g - 11, x - a, g - 2, leg);
  cv.drawLine(x, g - 24, x - a, g - 18, winter ? rgb(25, 25, 28) : sk); cv.drawLine(x, g - 24, x + a, g - 18, winter ? rgb(25, 25, 28) : sk);
}
void drawWalkerDog(int x, int g, int ph, int dir) {
  cv.fillCircle(x, g - 30, 4, rgb(190, 140, 100));
  cv.fillRect(x - 3, g - 26, 7, 12, rgb(90, 120, 170));
  cv.drawLine(x - 1, g - 14, x - 1 + (ph ? 2 : -2), g - 2, rgb(50, 50, 60)); cv.drawLine(x + 1, g - 14, x + 1 - (ph ? 2 : -2), g - 2, rgb(50, 50, 60));
  int dx = x + dir * 16;                                                 // dog on a leash
  cv.drawLine(x + dir * 3, g - 20, dx, g - 10, rgb(200, 60, 60));
  cv.fillRoundRect(dx - 6, g - 10, 12, 6, 2, rgb(160, 110, 60)); cv.fillCircle(dx + dir * 6, g - 11, 3, rgb(160, 110, 60));
  cv.drawFastVLine(dx - 4, g - 4, 4, rgb(120, 80, 40)); cv.drawFastVLine(dx + 4, g - 4, 4, rgb(120, 80, 40));
}
void drawKidScooter(int x, int g, int dir) {
  cv.fillCircle(x, g - 22, 3, rgb(230, 180, 140)); cv.fillRect(x - 2, g - 19, 5, 8, rgb(240, 120, 160));
  cv.drawLine(x, g - 11, x, g - 4, rgb(60, 60, 80));
  cv.drawFastHLine(x - 6, g - 3, 14, rgb(80, 80, 90)); cv.fillCircle(x - 6, g - 2, 2, C_DARK); cv.fillCircle(x + 7, g - 2, 2, C_DARK);
  cv.drawLine(MX(x, 7, dir), g - 3, MX(x, 6, dir), g - 18, rgb(80, 80, 90));
}
void drawBiker(int x, int g, int dir, uint16_t shirt) {
  uint16_t fr = rgb(40, 80, 160);
  cv.drawCircle(MX(x, -10, dir), g - 7, 6, C_DARK); cv.drawCircle(MX(x, 10, dir), g - 7, 6, C_DARK);
  cv.drawLine(MX(x, -10, dir), g - 7, MX(x, 0, dir), g - 9, fr); cv.drawLine(MX(x, 0, dir), g - 9, MX(x, 10, dir), g - 7, fr);
  cv.drawLine(MX(x, -2, dir), g - 18, MX(x, 0, dir), g - 9, fr); cv.drawLine(MX(x, -2, dir), g - 18, MX(x, 8, dir), g - 17, fr);
  cv.fillCircle(MX(x, 2, dir), g - 32, 4, rgb(220, 170, 130)); cv.fillRoundRect(MX(x, 2, dir) - 4, g - 37, 9, 4, 2, rgb(40, 120, 200));  // helmet
  cv.fillRect(MX(x, 0, dir) - 3, g - 28, 7, 10, shirt);
}
void drawSkier(int x, int g, int ph) {
  cv.fillRoundRect(x - 3, g - 35, 7, 4, 2, rgb(200, 40, 40));
  cv.fillCircle(x, g - 30, 4, rgb(220, 170, 130)); cv.fillRect(x - 3, g - 26, 7, 12, rgb(40, 90, 160));
  cv.drawLine(x - 1, g - 14, x - 2 + ph, g - 3, C_DARK); cv.drawLine(x + 1, g - 14, x + 2 - ph, g - 3, C_DARK);
  cv.drawFastHLine(x - 9, g - 1, 20, rgb(200, 60, 60)); cv.drawLine(x + 4, g - 22, x + 10, g - 2, rgb(120, 120, 120));
}
void drawFisherman(int x, int g, uint32_t t) {
  cv.fillRoundRect(x - 5, g - 37, 11, 4, 2, rgb(90, 110, 70));
  cv.fillCircle(x, g - 31, 4, rgb(210, 160, 120)); cv.fillRect(x - 4, g - 27, 9, 13, rgb(110, 130, 80));
  cv.fillRect(x - 4, g - 14, 4, 12, rgb(70, 70, 90)); cv.fillRect(x + 1, g - 14, 4, 12, rgb(70, 70, 90));
  int tip = (int)(sinf(t * 0.003f) * 2);
  cv.drawLine(x + 4, g - 22, x + 26, g - 40 + tip, rgb(120, 90, 50));
  cv.drawLine(x + 26, g - 40 + tip, x + 30, g - 18, rgb(200, 200, 200));
}
void drawSnowman(int x, int g) {
  cv.fillCircle(x, g - 10, 11, C_SNOW); cv.fillCircle(x, g - 27, 8, C_SNOW); cv.fillCircle(x, g - 39, 6, C_SNOW);
  cv.fillCircle(x - 2, g - 41, 1, C_DARK); cv.fillCircle(x + 2, g - 41, 1, C_DARK);
  cv.fillCircle(x + 5, g - 38, 2, C_NUT); cv.fillRect(x + 3, g - 41, 4, 2, C_CAP);          // acorn nose
  cv.drawLine(x - 7, g - 28, x - 18, g - 36, C_TRUNK); cv.drawLine(x + 7, g - 28, x + 17, g - 35, C_TRUNK);
  cv.fillCircle(x, g - 28, 1, C_DARK); cv.fillCircle(x, g - 23, 1, C_DARK);
}
void drawSledKid(int x, int y) {
  cv.fillRoundRect(x - 9, y - 3, 18, 4, 2, C_RED);
  cv.fillCircle(x, y - 10, 3, rgb(230, 180, 140)); cv.fillRect(x - 3, y - 7, 7, 5, rgb(60, 120, 220));
  cv.fillRoundRect(x - 3, y - 14, 7, 3, 1, rgb(240, 200, 40));
}
// legendary costumes
void drawGiantSquirrel(int x, int g, uint32_t t) {   // riding-squirrel inflatable holding the orange acorn
  uint16_t cB = rgb(160, 95, 50), cBD = rgb(120, 68, 35), cCR = rgb(235, 175, 110), cJK = SH_SHIRT;
  int bob = (int)(sinf(t * 0.008f) * 2);
  g += bob;
  cv.fillRoundRect(x + 1, g - 83, 24, 36, 6, cJK);                                       // Squirrel Hunter XP behind
  cv.fillRect(x + 8, g - 94, 11, 11, SH_SKIN); cv.fillRoundRect(x + 7, g - 99, 13, 7, 3, rgb(30, 30, 32));
  cv.drawPixel(x + 11, g - 90, C_DARK); cv.drawPixel(x + 16, g - 90, C_DARK); cv.drawFastHLine(x + 11, g - 86, 5, rgb(120, 60, 50));
  cv.fillRect(x + 10, g - 85, 7, 2, SH_BEARD);
  cv.fillRoundRect(x - 14, g - 48, 30, 34, 10, cB); cv.fillRoundRect(x - 8, g - 42, 18, 22, 8, cCR);
  cv.fillRoundRect(x - 12, g - 16, 10, 16, 4, cB); cv.fillRoundRect(x + 4, g - 16, 10, 16, 4, cB);
  cv.fillEllipse(x - 8, g - 1, 8, 3, cBD); cv.fillEllipse(x + 10, g - 1, 8, 3, cBD);
  cv.fillRoundRect(x - 22, g - 50, 8, 14, 3, rgb(40, 80, 200)); cv.fillRoundRect(x + 16, g - 50, 8, 18, 3, rgb(40, 80, 200));
  cv.fillRect(x + 16, g - 33, 9, 4, TFT_WHITE);
  cv.fillCircle(x + 1, g - 58, 15, cB); cv.fillEllipse(x + 1, g - 52, 11, 8, cCR);
  cv.fillTriangle(x - 12, g - 66, x - 8, g - 84, x - 2, g - 70, cB); cv.fillTriangle(x + 4, g - 70, x + 10, g - 84, x + 14, g - 66, cB);
  cv.fillCircle(x - 5, g - 60, 4, TFT_WHITE); cv.fillCircle(x + 7, g - 60, 4, TFT_WHITE);
  cv.fillCircle(x - 4, g - 60, 2, C_DARK); cv.fillCircle(x + 8, g - 60, 2, C_DARK);
  cv.fillCircle(x + 1, g - 54, 1, C_DARK); cv.fillTriangle(x - 3, g - 50, x + 5, g - 50, x + 1, g - 47, rgb(200, 50, 50));
  cv.fillCircle(x + 1, g - 33, 8, rgb(245, 120, 30)); cv.fillEllipse(x + 1, g - 40, 8, 3, cBD);
  cv.fillCircle(x - 9, g - 34, 4, cBD); cv.fillCircle(x + 11, g - 34, 4, cBD);
}
void drawBuckTooth(int x, int g, uint32_t t) {       // full inflatable: blue eyes, buck teeth, face window
  uint16_t cP = rgb(230, 175, 130), cPL = rgb(250, 230, 205), cBR = rgb(190, 120, 80);
  int bob = (int)(sinf(t * 0.007f) * 2);
  g += bob;
  cv.fillCircle(x + 22, g - 30, 14, cBR); cv.fillCircle(x + 26, g - 46, 10, cBR);         // tail
  cv.fillRoundRect(x - 16, g - 44, 32, 40, 12, cP);
  cv.fillRoundRect(x - 13, g - 6, 10, 6, 3, cBR); cv.fillRoundRect(x + 3, g - 6, 10, 6, 3, cBR);
  cv.fillCircle(x, g - 62, 20, cP);
  cv.fillTriangle(x - 18, g - 72, x - 14, g - 92, x - 6, g - 78, cP); cv.fillTriangle(x + 6, g - 78, x + 14, g - 92, x + 18, g - 72, cP);
  cv.fillEllipse(x, g - 56, 14, 9, cPL);
  cv.fillCircle(x - 8, g - 66, 5, TFT_WHITE); cv.fillCircle(x + 8, g - 66, 5, TFT_WHITE);
  cv.fillCircle(x - 8, g - 66, 3, rgb(40, 80, 220)); cv.fillCircle(x + 8, g - 66, 3, rgb(40, 80, 220));
  cv.fillCircle(x - 8, g - 66, 1, C_DARK); cv.fillCircle(x + 8, g - 66, 1, C_DARK);
  cv.fillEllipse(x, g - 58, 4, 3, rgb(90, 55, 35));
  cv.drawLine(x - 10, g - 54, x + 10, g - 54, C_DARK);
  cv.fillRoundRect(x - 7, g - 52, 14, 10, 3, rgb(120, 120, 130));                        // clear window, face inside
  cv.fillRect(x - 4, g - 50, 8, 6, SH_SKIN); cv.fillRect(x - 3, g - 46, 6, 2, SH_BEARD);
  cv.fillRect(x - 3, g - 54, 6, 6, TFT_WHITE); cv.drawFastVLine(x, g - 54, 6, C_DARK);    // buck teeth
}
// trail animals
void drawTurtlesLog(int x, int y, int n, uint32_t t) {
  cv.fillRoundRect(x - 22, y - 4, 44, 7, 3, T(C_TRUNK));
  for (int i = 0; i < n; i++) {
    int tx = x - 12 + i * 10, ty = y - 6 - (i == 2 ? 5 : 0);
    if (i == 2) tx = x - 7;
    cv.fillEllipse(tx, ty, 5, 3, rgb(60, 90, 50)); cv.drawFastHLine(tx - 3, ty, 6, rgb(200, 180, 60));
    cv.fillCircle(tx + 5, ty, 2, rgb(70, 100, 60));
  }
}
void drawFishJump(int x, int y, float p) {
  int fy = y - (int)(sinf(p * 3.14f) * 18);
  cv.fillEllipse(x + (int)(p * 16), fy, 6, 3, rgb(110, 140, 90));
  cv.fillTriangle(x + (int)(p * 16) - 6, fy, x + (int)(p * 16) - 10, fy - 3, x + (int)(p * 16) - 10, fy + 3, rgb(110, 140, 90));
  if (p > 0.9f || p < 0.1f) for (int i = 0; i < 3; i++) cv.fillCircle(x + i * 6 - 4, y, 1, C_RIVERL);
}
void drawDuck(int x, int y, bool baby) {
  int s = baby ? 1 : 2;
  cv.fillEllipse(x, y, 3 * s, 2 * s, baby ? rgb(240, 210, 80) : rgb(130, 100, 70));
  cv.fillCircle(x + 3 * s, y - 2 * s, 1 + s, baby ? rgb(240, 210, 80) : rgb(40, 110, 70));
  cv.drawPixel(x + 4 * s + 1, y - 2 * s, C_ORANGE);
}
void drawWoodpecker(int x, int y, uint32_t t) {
  int k = (t / 120) % 2;
  cv.fillEllipse(x + k, y, 3, 5, TFT_BLACK); cv.fillRect(x - 1 + k, y - 1, 3, 3, TFT_WHITE);
  cv.fillCircle(x + 1 + k, y - 5, 2, C_RED); cv.drawFastHLine(x + 3 + k, y - 5, 3, C_DARK);
}
void drawButterfly(int x, int y, uint32_t t) {
  int f = (t / 120) % 2;
  cv.fillTriangle(x, y, x - 4, y - 4 + f * 2, x - 4, y + 3, rgb(250, 160, 40));
  cv.fillTriangle(x, y, x + 4, y - 4 + f * 2, x + 4, y + 3, rgb(250, 160, 40));
  cv.drawFastVLine(x, y - 2, 4, C_DARK);
}

// ============================================================ THE TRAIL: TIME, SEASONS, WEATHER
// live values (what is happening now). Drawing uses tint/season/weather/snapSnow,
// which are set from these, or from the snapshot during activities and games.
int  lTint = 0, lSeason = 0, lWeather = 0;
int  dayDone = -1;                       // the trail day already set up
bool awayMode = false;                   // playing back time from deep sleep

int dayWeather(int d, int half) {        // 0 clear 1 rain 2 fog 3 storm 4 snowing 5 rainbow
  int s = (d / SEASON_DAYS) % 4;
  uint32_t r = fr(1, d * 2 + half) % 100;
  if (s == 3) return (r < 45) ? 4 : 0;
  int w = 0;
  if (s == 0) w = r < 25 ? 1 : r < 33 ? 2 : r < 37 ? 3 : 0;
  else if (s == 1) w = r < 10 ? 1 : r < 18 ? 3 : 0;
  else w = r < 18 ? 1 : r < 32 ? 2 : r < 35 ? 3 : 0;
  if (half == 1 && w == 0 && dayWeather(d, 0) == 1 && fr(6, d) % 2 == 0) w = 5;   // rainbow after rain
  return w;
}
void updateWorldState() {
  float tds = trailDayS();
  int d = worldDay();
  float frac = fmodf(fam.worldSec, tds) / tds;
  lTint = (frac < 0.667f) ? 0 : (frac < 0.8f) ? 1 : 2;
  lSeason = (d / SEASON_DAYS) % 4;
  lWeather = dayWeather(d, frac < 0.5f ? 0 : 1);
  if (lTint == 2 && lWeather == 5) lWeather = 0;
  bool winter = lSeason == 3;
  meltDay = winter && (fr(4, d) % 100 < 25) && (d % SEASON_DAYS) != 0;   // never the first winter day
  if (meltDay) lWeather = (fr(5, d) % 3 == 0) ? 4 : 0;
  snowGround = winter;
  snowedIn = winter && !meltDay;
  hotDay = lSeason == 1 && lWeather == 0 && fr(3, d) % 3 == 0;
  uint32_t c = fr(2, d) % 100;
  crowd = (c < 10 && !winter) ? 3 : c < 35 ? 0 : c < 75 ? 1 : 2;
  if (crowd == 2 && (lWeather != 0 || winter)) crowd = 1;
  if (lWeather == 1 || lWeather == 3) crowd = 0;
}
bool morning() { float tds = trailDayS(); return fmodf(fam.worldSec, tds) / tds < 0.3f; }
void useLiveScene() { tint = lTint; season = lSeason; weather = lWeather; snapSnow = snowGround; }
bool snapSnowS = false;            // the snow saved with the snapshot (snapSnow is what gets drawn)
void takeSnapshot() { snapTint = lTint; snapSeason = lSeason; snapWeather = lWeather; snapSnowS = snowGround; snapSnow = snowGround; }
void useSnapshot()  { tint = snapTint; season = snapSeason; weather = snapWeather; snapSnow = snapSnowS; }

// ============================================================ NUTS: THE ALLOWANCE
int dayCap()  { int t = ageTier(); return t == 0 ? 3 : t == 1 ? 6 : t == 2 ? 15 : 9; }
int gameCap(int g) { int t = ageTier(); int c = t == 0 ? 1 : t == 1 ? 2 : t == 2 ? 5 : 3; if (g == G_DASH && t == 2) c = 6; return c; }
int capPeriod() { return fam.speed ? worldDay() : worldDay() / 3; }   // #48: on Fast the allowance lasts 3 trail days (~10 min), like Normal
void capCheck() {                        // new allowance period
  int d = capPeriod();
  if (pet.capDay != d) { pet.capDay = d; pet.nutsToday = 0; pet.shakesToday = 0; pet.meltToday = 0; pet.snowmanToday = 0; }
}
int addNuts(int n, bool bypass) {        // returns how many were really added
  capCheck();
  if (n <= 0) { nuts = imax(0, nuts + n); return n; }
  int give = n;
  if (!bypass) {
    give = imin(n, imax(0, dayCap() - pet.nutsToday));
    pet.nutsToday += give;
    if (give < n) {
      char b[60];
      snprintf(b, sizeof(b), "%s's pockets are full today!", petName());
      toast(b);
    }
  }
  nuts += give;
  return give;
}

// ============================================================ LEARNING GAMES
bool learnable(int g) {                  // decided by destiny: no squirrel learns them all
  if (knows(g)) return false;
  if (GAMES[g].minStage > stage) return false;
  if (g == G_SNOW && !(lSeason == 3)) return false;
  if (GAMES[g].rare == 2 || retired(g)) return false;  // only Squirrel Hunter XP teaches these; resting games never
  int pct = GAMES[g].rare ? 22 : 68;
  return (int)(dr(10, g) % 100) < pct;
}
void queueCard(const char* title, const char* body, const char* result, int type, int pic);
void teachGame(int g, const char* how) {
  pet.known |= (1u << g);
  char b[200];
  snprintf(b, sizeof(b), "%s %s taught %s!", how, GAMES[g].teacher, petName());
  char full[230];
  snprintf(full, sizeof(full), "%s\nNew game: %s %s", b, GAMES[g].line1, GAMES[g].line2);
  queueCard("New game!", full, "", 1, 100 + g);
  saveGame();
}
int tryLearn(const char* how) {
  int cand[NG], n = 0;
  for (int g = 0; g < NG; g++) if (learnable(g)) cand[n++] = g;
  if (n == 0) return -1;
  int g = cand[dr(11, pet.learnIdx++) % n];
  teachGame(g, how);
  return g;
}
void checkCousin() {                     // the parent's favorite game, taught when old enough
  if (pet.teachLater < 0 || pet.teachLater >= NG) return;
  int g = pet.teachLater;
  if (GAMES[g].rare == 2 || retired(g)) { pet.teachLater = -1; return; }   // Squirrel Hunter XP's games aren't passed down
  if (GAMES[g].minStage > stage || knows(g)) { if (knows(g)) pet.teachLater = -1; return; }
  if (g == G_SNOW && lSeason != 3) return;
  pet.known |= (1u << g);
  pet.teachLater = -1;
  int pg = fam.treeN ? fam.tree[fam.treeN - 1].name : 0;
  char b[200];
  snprintf(b, sizeof(b), "%s's big cousin Acorn taught %s %s %s, %s's favorite game!", petName(), petName(),
           GAMES[g].line1, GAMES[g].line2, NAMES[pg]);
  queueCard("New game!", b, "", 1, 100 + g);
  saveGame();
}

// ============================================================ CARE, AGE, DEATH
void checkAlerts() {
  float v[4] = {hunger, happy, energy, cleanS};
  int worst = 0;
  for (int i = 0; i < 4; i++) {
    int lvl = v[i] <= 5 ? 3 : v[i] <= 10 ? 2 : v[i] <= 25 ? 1 : 0;
    if (lvl > alertLvl[i] && !awayMode && lvl > worst) worst = lvl;
    alertLvl[i] = lvl;
  }
  if (worst > 0 && sleepAlerts) alertBeeps(worst);
}
void die(int cause) {
  dead = cause;
  pet.dying = 0;
  hyperLeft = 0;
  recordToTree();
  saveGame();                            // saved BEFORE the goodbye
  stopMusic();
  startMusic(2);
  mode = M_DEAD; modeStart = nowMs();
}
// Real seconds of play. While "away" (deep sleep) everything is slower and safe.
void advanceTime(float realDt) {
  if (stage == 0 || dead) return;
  float pm = paceMul();
  float gdt = awayMode ? realDt / ASLEEP_SLOWDOWN : realDt;
  fam.worldSec += gdt;
  float elderSlow = isElder() ? 0.85f : 1.0f;
  hunger -= 100.0f / (HUNGER_EMPTY_S * pm) * gdt * (isHyper() ? 1.5f : 1.0f);
  happy  -= 100.0f / (HAPPY_EMPTY_S * pm) * gdt;
  cleanS -= 100.0f / (CLEAN_EMPTY_S * pm) * gdt;
  if (awayMode) energy += 100.0f / NAP_REFILL_S * realDt;
  else          energy -= 100.0f / (ENERGY_EMPTY_S * pm) * gdt * (snowedIn ? 0.8f : 1.0f);

  noPlaySec += gdt;
  float cap = 100;
  if (noPlaySec >= BORED_CAP0_S * pm) cap = 0;
  else if (noPlaySec >= BORED_CAP25_S * pm) cap = 25;
  else if (noPlaySec >= BORED_CAP50_S * pm) cap = 50;
  if (happy > cap) happy = cap;

  float floor = awayMode ? 15 : 0;       // time away never empties a bar
  hunger = clampf(hunger, floor, 100); happy = clampf(happy, floor, 100);
  energy = clampf(energy, 0, 100);     cleanS = clampf(cleanS, floor, 100);

  if (!awayMode) {
    bool draining = false;
    if (hunger <= 0) { health -= 100.0f / (HEALTH_HUNGER_S * pm) * gdt; draining = true; }
    if (happy  <= 0) { health -= 100.0f / (HEALTH_SAD_S * pm) * gdt;    draining = true; }
    if (cleanS <= 0) { health -= 100.0f / (HEALTH_DIRT_S * pm) * gdt;   draining = true; }
    bool wellCared = hunger > 25 && happy > 25 && energy > 10 && cleanS > 25;
    if (!draining && wellCared) health += 100.0f / (HEALTH_REFILL_S * pm) * gdt * elderSlow;
    health = clampf(health, 0, 100);
    if (health <= 33 && !sickNow && health > 0) { sickNow = true; sickTimes++; }
    if (health > 66) sickNow = false;
    if (wellCared && stage < 3) {
      growSec += gdt;
      float need = ((stage == 1) ? BABY_GROW_S : KID_GROW_S) * pm;
      if (growSec >= need) { stage++; growSec = 0; pendingGrow = true; }
    }
  }
  ageSec += gdt;
  if (hyperLeft > 0) hyperLeft = imax(0, (int)(hyperLeft * 1000 - gdt * 1000)) / 1000.0f;
  updateWorldState();
  checkAlerts();
  if (health <= 0 && !awayMode) pet.dying = 1;      // the goodbye waits for the main screen
}
// Death and old age only happen on the main screen, while resting, never mid-activity.
void checkDeath(uint32_t now) {
  if (dead || stage == 0 || mode != M_MAIN) return;
  if (since(now, modeStart) < 6000) return;           // never right after an activity
  if (pet.dying) { die(hunger <= 0 ? 1 : happy <= 0 ? 2 : 4); return; }
  if (stage == 3 && ageDays() >= oldAgeDay()) die(3);
}

// ============================================================ TIME AWAY (deep sleep)
void queueAwayCard(uint32_t secs);
void catchUp(uint32_t secs) {
  if (secs < 60 || stage == 0 || dead) return;
  float maxGame = trailDayS() * 1.5f;                  // at most a day and a half passes
  float realMax = maxGame * ASLEEP_SLOWDOWN;
  float real = imin((int)secs, (int)realMax);
  float h0 = health;
  awayMode = true;
  while (real > 0) { float step = real > 60 ? 60 : real; advanceTime(step); real -= step; }
  awayMode = false;
  health = imax((int)h0, (int)health);
  pet.dying = 0;
  queueAwayCard(secs);
}
void queueAwayCard(uint32_t secs) {
  char b[200], t[40];
  uint32_t h = secs / 3600, m = (secs % 3600) / 60;
  if (h > 0) snprintf(t, sizeof(t), "%lu hour%s", (unsigned long)h, h == 1 ? "" : "s");
  else snprintf(t, sizeof(t), "%lu minute%s", (unsigned long)m, m == 1 ? "" : "s");
  const char* what = hunger < 40 ? "took a long nap and got hungry!" : "took a long, cozy nap.";
  snprintf(b, sizeof(b), "While you were away: %s.\n%s %s", t, petName(), what);
  queueCard("Good morning!", b, "", 0, 0);
}

// ============================================================ SHAKE SURPRISES
void startMode(int m, uint32_t ms);
void tapAcorn();
void doShake(uint32_t now) {
  if (stage == 0) { if (now - tapTime > 350) tapAcorn(); return; }
  capCheck();
  if (pet.shakesToday >= SHAKES_PER_DAY) {             // fair play: no shake farming
    if (now - lastShakeEv > 4000) {
      lastShakeEv = now;
      char b[80];
      snprintf(b, sizeof(b), "%s %s is dizzy. Too much shaking isn't funzzies!", "Whooopsies!", petName());
      toast(b);
      wobbleUntil = now + 900;
    }
    return;
  }
  if (now - lastShakeEv < 10000 || (int)rnd(100) >= SHAKE_CHANCE) { wobbleUntil = now + 600; return; }
  lastShakeEv = now;
  pet.shakesToday++;
  if (stage == 1) { const int babyEv[3] = {1, 5, 6}; shakeEv = babyEv[rnd(3)]; }
  else shakeEv = (int)rnd(8);
  if (snowedIn && (shakeEv == 2 || shakeEv == 3 || shakeEv == 7)) shakeEv = 5;
  PLAY(J_CHATTER);
  startMode(M_SHAKEEV, 2400);
}

// ============================================================ IDLE LIFE
// Behaviors (beh):
//  0 walk 1 sit 2 nibble 3 dig+bury 4 dig up 5 groom 6 up a tree 7 bird flyby 8 baby yawn 9 tumble
// 10 sploot 11 face wash 12 lookout 13 tail flag 14 scratch 15 sneeze 16 fake bury 17 pinecone pile
// 18 squrge->zoomies->flippies 19 tail chase 20 butterfly pounce 21 river drink 22 hang upside down
// 23 carry leaves 24 baby trips 25 baby nods off 26 grey stretch 27 grey bench nap 28 night curl
// 29 flip-a-roo 30 turtles 31 fish jump 32 ducks/geese 33 squirrels chasing 34 woodpecker
// 35 carry a found treasure home 36 snow angel 37 tail sled 38 snowball 39 dive in drift
// 40 build snowman 41 den nap 42 den window 43 den count stash 44 den groom
uint32_t pinePileUntil = 0;
int  pinePileX = 0, carryItem = -1, nestFindToday = 0;
void toast(const char* s);
void say(const char* s, uint32_t ms) {
  char b[40];
  fillText(s, b, sizeof(b));
  strncpy(speech, b, sizeof(speech) - 1); speech[sizeof(speech) - 1] = 0;
  speechUntil = nowMs() + ms;
}
bool recentBeh(int b) { for (int i = 0; i < 4; i++) if (lastBeh[i] == b) return true; return false; }
int  findNest();                          // in activities
void pickBehavior(uint32_t now) {
  behStart = now;
  behX0 = sqX;
  if (isHyper()) { beh = 0; behDur = 1200; return; }
  int cand[48], wt[48], n = 0;
  int pl = place;
  bool river = placeHasRiver(pl), night = lTint == 2, rain = (lWeather == 1 || lWeather == 3);
  bool grey = isElder(), lastDay = stage == 3 && ageDays() >= oldAgeDay() - 1;
  int mood = moodLevel();
  #define ADD(b, w) do { if (n < 48 && !recentBeh(b)) { cand[n] = b; wt[n] = w; n++; } } while (0)
  if (inDen()) {
    ADD(41, 30); ADD(42, 20); ADD(43, 15); ADD(44, 15); ADD(1, 15); ADD(11, 10); ADD(14, 8); ADD(15, 5);
  } else if (stage == 1) {
    ADD(0, 30); ADD(1, 18); ADD(2, 14); ADD(8, 12); ADD(9, 8); ADD(24, 10); ADD(25, 8);
    if (!night && !rain && lSeason != 3) ADD(20, 8);
  } else {
    if (mood == 2) { ADD(1, 40); ADD(28, night ? 20 : 0); ADD(26, 10); }
    ADD(0, grey ? 18 : 26); ADD(1, 14); ADD(2, 10); ADD(3, 7); ADD(4, 7); ADD(5, 7); ADD(6, 6); ADD(7, 5);
    ADD(11, 7); ADD(12, 7); ADD(13, 5); ADD(14, 6); ADD(15, 4); ADD(16, 4); ADD(17, 4); ADD(29, funzzy() ? 5 : 0);
    if (!night && !rain && !snowGround && lWeather != 2) ADD(10, hotDay ? 14 : 6);
    if (!grey && mood == 0) { ADD(18, 6); ADD(19, 5); }
    if (!grey && !night && !rain && lSeason != 3) ADD(20, 5);
    if (river) { ADD(21, 7); if (!snowGround) { ADD(30, 6); ADD(31, 6); if (lSeason == 0 || lSeason == 2) ADD(32, 6); } }
    if (pl == 3) ADD(22, 7);
    if (pl == 2) ADD(23, 7);
    if (pl == 2 || pl == 3 || pl == 5) { ADD(33, 6); ADD(34, 5); }
    if (grey) { ADD(26, 9); if (pl == 1 || pl == 5 || pl == 6) ADD(27, lastDay ? 25 : 10); }
    if (lastDay) { ADD(1, 20); ADD(28, 10); }
    if (night) ADD(28, 12);
    if (meltDay) { ADD(36, 9); ADD(37, 9); ADD(38, 8); ADD(39, 7); if (!pet.snowmanToday) ADD(40, 12); }
    if (nestFindToday < 2 && !night && (int)(dr(31, worldDay() * 8 + nestFindToday) % 100) < 30) ADD(35, 6);
  }
  #undef ADD
  if (n == 0) { beh = 1; behDur = 2500; }
  else {
    int tot = 0; for (int i = 0; i < n; i++) tot += wt[i];
    int r = (int)rnd(imax(1, tot)); beh = cand[0];
    for (int i = 0; i < n; i++) { if (r < wt[i]) { beh = cand[i]; break; } r -= wt[i]; }
  }
  for (int i = 3; i > 0; i--) lastBeh[i] = lastBeh[i - 1];
  lastBeh[0] = beh;
  static const uint16_t tDUR[45] = {2600, 2500, 2800, 3600, 3600, 2600, 4200, 3000, 2200, 1400,
                                   4500, 2600, 2800, 2400, 2200, 1800, 3800, 4000, 4200, 3200,
                                   3400, 3200, 4000, 4200, 2800, 3200, 2600, 6000, 5000, 3000,
                                   5000, 2600, 5000, 4500, 3600, 4200, 3200, 3600, 3200, 3000,
                                   7000, 6000, 4500, 3500, 3000};
  behDur = tDUR[beh];
  if (beh == 0) behDur = 2400 + rnd(1500);
  if (grey) behDur = behDur * 6 / 5;
  if (rnd(2)) sqDir = -sqDir;
  if (beh == 13) PLAY(J_CHUK);
  if (beh == 15) PLAY(J_ACHOO);
  if (beh == 17) { pinePileUntil = now + 90000; pinePileX = (int)sqX + 28; }
  if (beh == 35) carryItem = -2;            // decided when he gets home
  if (beh == 40) { pet.snowmanToday = 1; jAdd(J_SNOWMAN); }
}

void updateBehavior(uint32_t now, float dt) {
  if (since(now, behStart) >= behDur) {
    if (beh == 35) { int t = findNest(); if (t >= 0) { char b[80]; snprintf(b, sizeof(b), "%s brought home %s!", petName(), t < 100 ? NEST_TREASURE[t] : NEST_STUFF[t - 100]); toast(b); } nestFindToday++; noteNestFind(); }
    pickBehavior(now);
  }
  float p = clampf((float)since(now, behStart) / (float)imax(1, (int)behDur), 0, 1);
  int sw = SCW;
  if (beh == 0 || beh == 35 || (beh == 18 && p > 0.3f && p < 0.8f) || beh == 37) {
    float sp = isHyper() ? 75 : (stage == 1 ? 9 : 20);
    if (beh == 18) sp = 110;
    if (beh == 37) sp = 60;
    if (isElder()) sp *= 0.7f;
    sqX += sqDir * sp * dt;
    if (beh != 37) sceneScroll += sqDir * sp * dt * 0.6f;
    if (sqX < 26) { sqX = 26; sqDir = 1; }
    if (sqX > sw - 27) { sqX = sw - 27; sqDir = -1; }
  } else if (beh == 6) {
    if (p < 0.2f) sqX = behX0 + (22 - behX0) * (p / 0.2f);
  } else if (beh == 42) {
    float tx = sw - 52;
    sqX += (tx - sqX) * clampf(dt * 2, 0, 1);
  }
}

void drawSploot(int cx, int gy) {                 // flat on the belly, legs stretched out behind
  int s = stage == 1 ? 1 : stage == 2 ? 2 : 3;
  int bw = 12 + s * 3, bh = 4 + s;
  cv.fillEllipse(cx, gy - bh, bw, bh + 1, F_OUT); cv.fillEllipse(cx, gy - bh, bw - 1, bh, F_BODY);
  cv.fillEllipse(cx + 1, gy - 2, bw * 2 / 3, 2, C_BELLY);
  cv.fillEllipse(cx + bw + 2, gy - 3, 5 + s, 2, F_OUT); cv.fillEllipse(cx + bw + 2, gy - 3, 4 + s, 1, F_TAIL);
  cv.fillCircle(cx + bw + 10, gy - 8 - s, 6 + s, F_OUT); cv.fillCircle(cx + bw + 10, gy - 8 - s, 5 + s, F_TAIL);
  int hx = cx - bw - 4, hy = gy - 5 - s;
  cv.fillCircle(hx, hy, 6 + s, F_OUT); cv.fillCircle(hx, hy, 5 + s, F_BODY);
  cv.fillTriangle(hx - 6, hy - 4, hx - 4, hy - 12 - s, hx, hy - 5, F_OUT);
  cv.fillTriangle(hx + 1, hy - 5, hx + 5, hy - 12 - s, hx + 6, hy - 3, F_OUT);
  cv.drawFastHLine(hx - 4, hy - 1, 3, C_DARK); cv.drawFastHLine(hx + 1, hy - 1, 3, C_DARK);
  cv.fillCircle(hx - 1, hy + 2, 1, C_DARK); cv.fillCircle(hx - 5, hy + 1, 1, C_PINK);
  cv.fillEllipse(hx - 4, gy - 1, 4, 1, F_TAIL);
}
void drawPet(int cx, int gy, uint32_t t, int pose, int mood, int bounce);
void drawBubble(int x, int y, const char* s) {     // speech bubble, kept on screen
  int w = (int)strlen(s) * 6 + 8;
  int bx = clampi(x - w / 2, 2, SCW - w - 2), by = imax(ST + 2, y - 14);
  cv.fillRoundRect(bx, by, w, 13, 4, TFT_WHITE);
  cv.drawRoundRect(bx, by, w, 13, 4, C_DARK);
  int tx = clampi(x, bx + 6, bx + w - 6);
  cv.fillTriangle(tx - 3, by + 12, tx + 3, by + 12, tx, by + 16, TFT_WHITE);
  textAt(s, bx + 4, by + 3, 1, C_DARK);
}
int petTop() { return G - (stage == 1 ? 34 : stage == 2 ? 46 : 56); }

void drawMainPet(uint32_t now) {
  int mood = moodLevel();
  float p = clampf((float)since(now, behStart) / (float)imax(1, (int)behDur), 0, 1);
  if (sqX > SCW - 27) sqX = SCW - 27;
  int x = (int)sqX;
  if (pinePileUntil > now && !snowedIn) {                      // pinecone scraps stay a while
    for (int i = 0; i < 5; i++) cv.fillEllipse(pinePileX + (i % 3) * 4 - 4, G - 1 - (i / 3) * 2, 2, 1, rgb(140, 95, 50));
  }
  if (meltDay && pet.snowmanToday && beh != 40) drawSnowman(imin(SCW - 22, 30 + (int)(sceneSeed % 40)), G);
  if (now < wobbleUntil) {
    x += (int)(sinf((wobbleUntil - now) * 0.05f) * 4);
    drawPet(x, G, now, 0, mood, 0);
    drawSkiggles(x - 34, G - 14, now);
    return;
  }
  int top = petTop();
  switch (beh) {
    case 0: case 35: {
      drawPet(x, G, now, stage == 1 ? 0 : 3, mood, ((now / (isHyper() ? 70 : 150)) % 2) * (stage == 1 ? 1 : 3));
      if (beh == 35) { int t = (int)(dr(32, worldDay() * 8 + nestFindToday) % NNEST); drawTreasureIcon(t, x + sqDir * 14, top + 16); }
      if (isHyper()) drawSkiggles(sqDir > 0 ? x - 42 : x + 30, G - 10, now);
      break;
    }
    case 2: fxEat = p; drawPet(x, G, now, 2, 0, (now / 160) % 2); fxEat = 0; break;
    case 3: case 16: {                                          // dig and bury (16: a pretend bury)
      int hx = x + 32;
      cv.fillEllipse(hx, G + 1, 7, 3, T(C_TRUNKD));
      if (p < 0.6f) {
        for (int i = 0; i < 3; i++) cv.fillRect(hx - 4 + ((now / 70 + i * 5) % 12), G - 6 - ((now / 50 + i * 7) % 10), 2, 2, T(C_TRAILD));
        if (beh == 3) drawSmallAcorn(hx, G - 10 + (int)(p * 14), C_NUT);
      } else cv.fillEllipse(hx, G - 1, 7, 4, T(C_TRAILD));
      if (beh == 16) {                                           // a blue jay watches... and gets fooled
        drawBird(x - 34, imax(ST + 20, top - 6), 0, C_JAY, rgb(40, 80, 170));
        if (p > 0.7f) drawBubble(x - 34, top - 10, "?");
      }
      drawPet(x, G, now, 0, mood, p < 0.6f ? (now / 110) % 2 : 0);
      break;
    }
    case 4: {
      int hx = x - 32;
      if (p < 0.5f) {
        for (int i = 0; i < 3; i++) cv.fillRect(hx - 4 + ((now / 70 + i * 5) % 12), G - 6 - ((now / 50 + i * 7) % 10), 2, 2, T(C_TRAILD));
        cv.fillEllipse(hx, G + 1, 7, 3, T(C_TRUNKD));
        drawPet(x, G, now, 0, mood, (now / 110) % 2);
      } else {
        cv.fillEllipse(hx, G + 1, 7, 3, T(C_TRUNKD));
        drawSmallAcorn(hx, G - 6 - (int)((p - 0.5f) * 20), C_NUT);
        drawPet(x, G, now, 4, 0, 0);
      }
      break;
    }
    case 5: case 44:
      drawPet(x, G, now, 0, mood, 0);
      drawTwinkle(x + 30, G - 30, now, 0, TFT_WHITE); drawTwinkle(x + 36, G - 14, now, 5, C_GOLD); drawTwinkle(x - 28, G - 24, now, 9, TFT_WHITE);
      break;
    case 6: {
      cv.fillRect(4, ST, 12, G - ST + 2, T(C_TRUNK));
      cv.drawFastVLine(8, ST, G - ST, T(C_TRUNKD));
      int up = 0;
      if (p > 0.2f && p < 0.6f) up = (int)((p - 0.2f) / 0.4f * 46);
      else if (p >= 0.6f) up = (int)((1.0f - p) / 0.4f * 46);
      drawPet(x, G, now, up > 0 ? 3 : 0, mood, up);
      break;
    }
    case 7: {
      int bx = (int)(p * (SCW + 45)) - 20;
      drawBird(bx, ST + 26 + (int)(sinf(p * 9) * 5), (now / 120) % 2, C_JAY, rgb(40, 80, 170));
      drawPet(x, G, now, 0, mood, 0);
      if ((now / 250) % 2) textAt("!", x - 3, top - 8, 2, C_RED);
      break;
    }
    case 8: case 25: {                                            // yawn / nod off and jerk awake
      bool nod = beh == 25 && p < 0.75f;
      drawPet(x, G, now, nod || beh == 8 ? 1 : 0, mood, (beh == 25 && p >= 0.75f && p < 0.8f) ? 4 : 0);
      if (beh == 8) textAt("o", x + 20, G - 34, 1, TFT_WHITE);
      else if (nod) textAt("z", x + 18, top - 4 - (int)(p * 10), 1, TFT_WHITE);
      else drawBubble(x, top - 4, "!");
      break;
    }
    case 9: case 24: {                                            // tumble / trip over the tail
      int arc = (int)(sinf(p * 3.1416f) * 12);
      drawPet(x + (int)(sinf(p * 6.28f) * 5), G, now, 4, 0, arc);
      if (beh == 24 && p > 0.5f) drawSkiggles(x + 20, G - 6, now);
      break;
    }
    case 10: drawSploot(x, G); break;
    case 11: {                                                    // face wash with both paws
      drawPet(x, G, now, 0, mood, 0);
      int fy = top + 18 + ((now / 140) % 2) * 3;
      cv.fillCircle(x - 6, fy, 3, F_OUT); cv.fillCircle(x - 6, fy, 2, F_BODY);
      cv.fillCircle(x + 6, fy, 3, F_OUT); cv.fillCircle(x + 6, fy, 2, F_BODY);
      break;
    }
    case 12: {                                                    // lookout: tall on the back legs
      drawPet(x, G, now, 0, mood, 5);
      if (p > 0.3f && p < 0.6f) drawSkiggles(x - 30, top + 4, now);
      break;
    }
    case 13: {                                                    // tail flag: chuk-chuk!
      drawPet(x + ((now / 80) % 2), G, now, 0, mood, (now / 120) % 2);
      if (p < 0.6f) drawBubble(x, top - 2, "chuk-chuk!");
      cv.fillEllipse((int)(p * (SCW + 80)) - 40, G + 3, 16, 3, T(C_TRAILD));      // a hawk's shadow passes
      break;
    }
    case 14: {
      drawPet(x, G, now, 0, mood, 0);
      int k = (now / 70) % 2;
      cv.fillEllipse(x + 14, top + 12 + k * 3, 4, 3, F_TAIL);
      drawSkiggles(x + 20, top + 14, now);
      break;
    }
    case 15:
      drawPet(x + (p > 0.5f && p < 0.6f ? 3 : 0), G, now, p > 0.5f ? 1 : 0, mood, p > 0.5f && p < 0.6f ? 4 : 0);
      if (p > 0.45f) drawBubble(x, top - 2, "achoo!");
      break;
    case 17: {                                                    // chewing a pinecone
      drawPet(x, G, now, 2, 0, (now / 160) % 2);
      cv.fillEllipse(x, top + 22, 4, 6, rgb(140, 95, 50));
      for (int i = 0; i < 3; i++) if (p > 0.2f * (i + 1)) cv.fillEllipse(x + 22 + i * 4, G - 1, 2, 1, rgb(140, 95, 50));
      break;
    }
    case 18: {                                                    // squrge, zoomies, flippies!
      if (p < 0.3f) {
        drawPet(x + ((now / 40) % 2) - 1, G, now, 0, 0, 0);
        drawSkiggles(x - 34, G - 12, now); drawSkiggles(x + 24, G - 12, now);
      } else if (p < 0.8f) {
        drawPet(x, G, now, 3, 0, ((now / 60) % 2) * 4);
        drawSkiggles(sqDir > 0 ? x - 44 : x + 30, G - 10, now);
      } else {
        float f = (p - 0.8f) / 0.2f;
        drawPet(x, G, now, 4, 0, (int)(sinf(f * 3.14f) * 26));
        if (funzzy()) drawBubble(x, top - 26, "Funs-see?");
      }
      break;
    }
    case 19: {                                                    // chase own tail, then dizzy
      int k = (now / 120) % 2;
      drawPet(x + (k ? 3 : -3), G, now, 3, 0, k * 2);
      drawSkiggles(x - 30, G - 8, now);
      if (p > 0.8f) for (int i = 0; i < 3; i++) drawSparkle(x + (int)(cosf(now * 0.01f + i * 2.1f) * 14), top + 2, 2, TFT_WHITE);
      break;
    }
    case 20: {                                                    // butterfly pounce... and miss
      int bx = x + 30 + (int)(sinf(now * 0.006f) * 10), by = top + (int)(cosf(now * 0.005f) * 8);
      if (p > 0.7f) { bx += (int)((p - 0.7f) * 160); by -= (int)((p - 0.7f) * 120); }
      drawButterfly(bx, by, now);
      drawPet(x + (p > 0.6f && p < 0.75f ? 8 : 0), G, now, p > 0.6f ? 4 : 0, 0, (p > 0.6f && p < 0.75f) ? 10 : 0);
      break;
    }
    case 21: {                                                    // a drink from the Black River
      drawPet(x, G, now, 2, mood, 0);
      for (int i = 0; i < 3; i++) cv.drawEllipse(x - 20, G - 22, 3 + (int)(p * 10) + i * 4, 1 + i, T(C_RIVERL));
      break;
    }
    case 22: {                                                    // hanging upside down from a branch
      cv.fillRect(0, top - 18, SCW, 4, T(C_TRUNK));
      drawPet(x, G, now, 4, 0, G - top - 4);
      fxEat = p; cv.fillEllipse(x, top - 2, 3, 4, rgb(140, 95, 50)); fxEat = 0;
      break;
    }
    case 23: {                                                    // carrying leaves to fix the nest
      cv.fillRect(SCW - 16, ST, 12, G - ST, T(C_TRUNK));
      int up = p > 0.5f ? (int)((p - 0.5f) * 2 * 50) : 0;
      int xx = p < 0.5f ? x + (int)((SCW - 34 - x) * p * 2) : SCW - 34;
      drawPet(xx, G, now, 3, 0, up);
      drawLeaf(xx - 8, G - up - (stage == 2 ? 30 : 36), C_LEAF2); drawLeaf(xx, G - up - (stage == 2 ? 32 : 38), C_MAPLE2);
      break;
    }
    case 26: drawPet(x, G, now, p > 0.3f && p < 0.7f ? 4 : 0, mood, 0); if (p > 0.3f && p < 0.7f) drawBubble(x, top - 6, "oof"); break;
    case 27: {                                                    // a nap on the trail bench
      drawBench(x, G);
      drawPet(x, G - 10, now, 1, mood, 0);
      textAt("z", x + 18, top - 14 - (int)(p * 8) % 8, 1, TFT_WHITE);
      break;
    }
    case 28: drawPet(x, G, now, 1, mood, 0); drawFireflies(now); break;
    case 29: {                                                    // flip-a-roo: a slow, wiggly spin
      int k = (int)(p * 8) % 2;
      drawPet(x + (k ? 2 : -2), G, now, 4, 0, (int)(fabsf(sinf(p * 6.28f)) * 6));
      drawSkiggles(x - 34, G - 16, now);
      if (p > 0.6f && funzzy()) drawBubble(x, top - 10, "Funs-see?");
      break;
    }
    case 30: {                                                    // turtles stacked on a log
      int n = p > 0.75f ? 2 : 3;
      drawTurtlesLog(SCW / 2 + 30, G - 32, n, now);
      if (p > 0.75f && p < 0.82f) for (int i = 0; i < 3; i++) cv.fillCircle(SCW / 2 + 24 + i * 6, G - 26, 1, C_RIVERL);
      drawPet(x > SCW / 2 ? SCW / 2 - 30 : x, G, now, 0, 0, 0);
      if (p > 0.76f && funzzy()) drawBubble(x, top - 6, "Whooopsies!");
      break;
    }
    case 31: {
      float f = clampf((p - 0.3f) / 0.4f, 0, 1);
      if (p > 0.3f && p < 0.7f) drawFishJump(SCW / 2 + 20, G - 30, f);
      drawPet(x, G, now, 0, mood, (p > 0.45f && p < 0.55f) ? 6 : 0);
      break;
    }
    case 32: {                                                    // ducklings (spring) or geese in a V (fall)
      if (lSeason == 0) {
        int dx = (int)(p * (SCW + 60)) - 30;
        drawDuck(dx, G - 30, false);
        for (int i = 1; i <= 4; i++) drawDuck(dx - i * 9, G - 30, true);
      } else {
        int gx = (int)(p * (SCW + 80)) - 40;
        for (int i = 0; i < 5; i++) { int o = i - 2; drawBird(gx - abs(o) * 10, ST + 20 + o * 5, (now / 200) % 2, rgb(110, 100, 90), rgb(60, 55, 50)); }
      }
      drawPet(x, G, now, 0, mood, 0);
      break;
    }
    case 33: {                                                    // two squirrels chase around a trunk
      int tx = SCW - 30;
      // the far side first (half hidden by the trunk), then the trunk, then the near side: no blinking
      for (int pass = 0; pass < 2; pass++) {
        if (pass == 1) { cv.fillRect(tx - 6, ST, 12, G - ST, T(C_TRUNK)); cv.drawFastVLine(tx - 2, ST, G - ST, T(C_TRUNKD)); }
        for (int i = 0; i < 2; i++) {
          float a = p * 4.0f * 6.2832f / 6.0f + i * 1.4f;      // about 4 laps, a real chase up the tree
          bool front = cosf(a) > 0;
          if (front != (pass == 1)) continue;
          int sx = tx + (int)(sinf(a) * 10), sy = G - 10 - (int)(fmodf(p * 2 + i * 0.2f, 1.0f) * (G - ST - 30));
          drawOtherSquirrel(sx, sy, now, (fur + 1 + i) % 3, 3, 0);  // #51 (12/16, his find): the two OTHER fur colors, never a copy of your squirrel
        }
      }
      drawPet(x > SCW - 70 ? SCW - 80 : x, G, now, 0, 0, 0);
      if (p > 0.85f && funzzy()) drawBubble(x, top - 6, "Funs-see?");
      break;
    }
    case 34: {
      int tx = SCW - 24;
      cv.fillRect(tx - 6, ST, 12, G - ST, T(C_TRUNK));
      drawWoodpecker(tx - 9, ST + 40, now);
      drawPet(x, G, now, 0, mood, ((now / 240) % 2));
      break;
    }
    case 36: {                                                    // snow angel
      cv.fillEllipse(x, G - 2, 18, 5, C_SNOWS);
      cv.drawEllipse(x, G - 2, 18 + ((now / 200) % 2) * 3, 6, rgb(190, 200, 225));
      drawSploot(x, G);
      break;
    }
    case 37: {                                                    // tail sled
      drawPet(x, G, now, 4, 0, 0);
      for (int i = 0; i < 4; i++) cv.fillCircle(x - sqDir * (20 + i * 5), G - 4 - (i % 2) * 3, 2, C_SNOW);
      if (funzzy() && p < 0.5f) drawBubble(x, top - 6, "Weeeeooo!");
      break;
    }
    case 38: {                                                    // snowball at a tree... plop on the head
      int tx = SCW - 22;
      drawTree(0, tx, G, 70);
      if (p < 0.4f) { drawPet(x, G, now, 4, 0, 0); cv.fillCircle(x + 14, top + 10, 4, C_SNOW); }
      else if (p < 0.7f) { float f = (p - 0.4f) / 0.3f; cv.fillCircle(x + (int)((tx - x) * f), top - (int)(sinf(f * 3.14f) * 20), 4, C_SNOW); drawPet(x, G, now, 0, 0, 0); }
      else { drawPet(x, G, now, 1, 1, 0); cv.fillEllipse(x, top + 4, 8, 4, C_SNOW); drawBubble(x, top - 10, W_OOPS()); }
      break;
    }
    case 39: {                                                    // dive into a drift, tail sticking out
      cv.fillEllipse(x, G - 6, 24, 12, C_SNOW);
      if (p < 0.3f) drawPet(x - 24 + (int)(p * 80), G, now, 3, 0, (int)(sinf(p * 10) * 10));
      else { cv.fillCircle(x + 6, G - 18, 6, F_OUT); cv.fillCircle(x + 6, G - 18, 5, F_TAIL); }
      break;
    }
    case 40: {                                                    // building a snowman
      int sx = imin(SCW - 22, 30 + (int)(sceneSeed % 40));
      int s = (int)(p * 4);
      if (s >= 1) cv.fillCircle(sx, G - 10, 11, C_SNOW);
      if (s >= 2) cv.fillCircle(sx, G - 27, 8, C_SNOW);
      if (s >= 3) drawSnowman(sx, G);
      drawPet(sx + 30, G, now, 4, 0, (now / 150) % 2 * 2);
      break;
    }
    case 41: drawPet(SCW / 2 - 6, SB - 14, now, 1, mood, 0); textAt("z", SCW / 2 + 16, SB - 50 - (int)(p * 10), 1, TFT_WHITE); break;
    case 42: drawPet(x, SB - 10, now, 0, mood, 4); break;
    case 43: drawPet(46, SB - 10, now, 2, 0, (now / 200) % 2); break;
    default: drawPet(x, G, now, 0, mood, (now / 600) % 2); break;
  }
}

// ============================================================ SKY AND TRAIL EVENTS (main screen)
// evKind: 1 jogger 2 walker+dog 3 biker 4 kid on scooter 5 fisherman 6 PT soldiers 7 skier
//         8 SHXP riding 9 SHXP walking 10 SHXP rain dash 11 Giant Squirrel 12 Big Buck-Tooth
//         13 sledding kids 14 kayak
bool pendEx[NEX];
int  evDir = 1;
float evX = 0;
bool peopleHere() {                    // at night only Squirrel Hunter XP rides by (startPeople checks)
  if (inDen()) return false;
  return true;
}
int placePeopleWeight(int pl) { return (pl == 1 || pl == 6 || pl == 9) ? 3 : (pl == 5 || pl == 7 || pl == 10 || pl == 14 || pl == 17) ? 2 : (pl == 0 || pl == 4 || pl == 8 || pl == 11 || pl == 15) ? 2 : 1; }
void startSky(uint32_t now, int kind) {
  skyKind = kind; skyStart = now; skyPair = (kind == 0 && rnd(3) == 0);
  evDir = rnd(2) ? 1 : -1;
  if (kind == 2) PLAY(J_WHUP);
}
void endSky() {
  static const int tJS[6] = {J_APACHE, J_BLACKHAWK, J_CHINOOK, J_FALCON, J_EAGLE, J_UFO};
  if (skyKind >= 0 && skyKind <= 5) {
    jAdd(tJS[skyKind]);
    if (skyKind <= 2) pendEx[EX_HELI] = true;
    if (skyKind == 4) toast("A bald eagle over the Black River!");
    if (skyKind == 5) {
      pendEx[EX_AREA51] = true;
      if (dr(22, 2) % 4 == 0 && !((pet.owned >> W_ALIEN) & 1)) {
        pet.owned |= (1u << W_ALIEN);
        queueCard("Legendary!", "A UFO hovered over Thompson Park... and a tiny pair of alien antennae floated down for $!", "New in the Wardrobe", 7, 0);
      } else toast("A UFO over Thompson Park?!");
    }
  }
  skyKind = -1;
}
int pickHeli() {
  int r = (int)rnd(100);
  int chin = place == 7 ? 17 : 10;
  return r < chin ? 2 : r < chin + 30 ? 1 : 0;
}
void shxpLook(uint32_t r, int* hat, int* outfit) {
  // his outfit-by-temperature rules (official look, 12/10): squirrel hat except on hot days (black beanie);
  // warm = black long-sleeve, mild = gray sweater, cold = black jacket + gloves
  *hat = hotDay ? 1 : 0;
  int o;
  if (snowGround || lSeason == 3) o = 2;
  else if (lSeason == 1) o = 0;
  else if (lSeason == 0) o = ((r >> 9) % 2) ? 0 : 1;
  else o = ((r >> 11) % 3 == 0) ? 2 : 1;
  *outfit = o;
}
void startPeople(uint32_t now) {
  int d = worldDay();
  uint32_t r = dr(20, d * 64 + pet.peopleIdx++);
  bool raining = (lWeather == 1 || lWeather == 3), snowing = lWeather == 4;
  bool night = lTint == 2;
  if (night && (raining || snowing || snowGround)) return;   // nobody out on a dark wet night
  evOpt = 0; evOpt2 = 0; evDir = (r >> 3) % 2 ? 1 : -1;
  int kind = -1;
  bool legendOK = (dr(21, 0) % 3) == 0;     // only some squirrels' destinies include a legend
  if (legendOK && !night && (r >> 5) % LEGEND_ONE_IN == 0 && !raining && !snowing) {
    if (lSeason == 2) kind = 11; else if (lSeason == 0 || lSeason == 1) kind = 12;
  }
  if (kind < 0 && (r >> 12) % CAMEO_ONE_IN == 0) {
    if (raining) kind = ((r >> 17) % 4 == 0) ? 10 : -1;
    else if (snowing) kind = -1;
    else if (snowGround) kind = 9;
    else kind = 8;
    if (kind > 0) {
      int hat, outfit; shxpLook(r >> 20, &hat, &outfit);
      int basket = ((r >> 24) % 40 == 0) ? 1 : 0;
      evOpt2 = outfit * 100 + hat * 10 + basket;
      if (kind == 8 && (r >> 28) % 10 < 4) evOpt = 1;                // scares a snack out of his mouth
    }
  }
  if (kind < 0 && night) return;                              // after dark, only Squirrel Hunter XP rides by
  if (kind < 0) {
    if (raining || snowing) { if ((r >> 7) % 3 == 0 && !snowGround) kind = 1; else return; }
    else if (meltDay) kind = (place == 5 && (r >> 7) % 2) ? 13 : ((r >> 8) % 3 == 0 ? 6 : 7);
    else if (morning() && (place == 1 || place == 7 || place == 6) && (r >> 7) % 4 == 0) kind = 6;
    else if (place == 4 && (r >> 7) % 3 == 0) kind = 14;
    else {
      int k = (int)((r >> 9) % 10);
      kind = k < 3 ? 1 : k < 5 ? 2 : k < 7 ? 3 : k < 8 ? 4 : 5;
      if (kind == 5 && !placeHasRiver(place)) kind = 1;
      if (kind == 1 && (r >> 14) % 4 == 0) evOpt = 2;                // crumbs fall out of a pocket
      if (kind == 2 && (r >> 14) % 3 == 0) evOpt = 3;                // the dog barks
      if (kind == 4 && (r >> 14) % 2 == 0) evOpt = 4;                // the kid waves
      if (kind == 2 && evOpt == 0 && (r >> 15) % 5 == 0) evOpt = 5;  // a dropped wrapper
    }
  }
  evKind = kind; evStart = now;
  evDur = (kind == 5) ? 9000 : (kind == 6) ? 7000 : (kind == 11 || kind == 12) ? 9000 : (kind == 3 || kind == 8 || kind == 10) ? 4200 : 6500;
  if (kind == 8 || kind == 9 || kind == 10) playApacheWarning();   // Squirrel Hunter XP is around: his alert, the Apache warning (12/13)
  if (kind == 11 || kind == 12) PLAY(J_LEGEND);
}
void endPeople() {
  switch (evKind) {
    case 6:  jAdd(J_PT); pendEx[EX_PT] = true; break;
    case 8:  jAdd(J_SHXP); if (evOpt2 % 10 == 1) jAdd(J_BOTH); jAdd(J_CHESTNUT); pendEx[EX_CHESTNUT] = true;
             if (evOpt == 1) jAdd(J_SNACK);
             pendEx[EX_SHXP] = true;
             // Squirrel Hunter XP's own games: only he teaches them
             if (stage >= 2 && !knows(G_TRAIL)) { pet.shxpTaught |= 1; teachGame(G_TRAIL, "He hopped off the e-bike. On the trail,"); }
             else if (stage >= 3 && knows(G_TRAIL) && !knows(G_KART) && lSeason != 3 && !snowGround) { pet.shxpTaught |= 2; teachGame(G_KART, "He brought an acorn kart. At Thompson Park,"); }
             break;
    case 9:  jAdd(J_SHXPWALK); break;
    case 10: jAdd(J_SHXPRAIN); break;
    case 11: jAdd(J_GIANT); if (dr(22, 0) % 8 == 0 && !((pet.owned >> W_SUIT1) & 1)) { pet.owned |= (1u << W_SUIT1); queueCard("Legendary!", "The Giant Squirrel left a tiny riding-squirrel suit for $!", "New in the Wardrobe", 7, 0); }
             else if (!((pet.owned >> W_PLUSH) & 1)) { pet.owned |= (1u << W_PLUSH); }
             break;
    case 12: jAdd(J_BUCK); if (dr(22, 1) % 8 == 0 && !((pet.owned >> W_SUIT2) & 1)) { pet.owned |= (1u << W_SUIT2); queueCard("Legendary!", "The Big Buck-Tooth Squirrel left a tiny buck-tooth suit for $!", "New in the Wardrobe", 7, 0); } break;
    case 13: jAdd(J_SLED); break;
    case 1:  if (evOpt == 2) { hunger = clampf(hunger + 4, 0, 100); jAdd(J_SNACK); } break;
    case 4:  if (evOpt == 4) { happy = clampf(happy + 2, 0, 100); jAdd(J_WAVE); } break;
    case 2:  if (evOpt == 5) { jAdd(J_LITTER); toast("$ helped keep the trail clean!"); } break;
  }
  evKind = -1;
}
void updateTrailEvents(uint32_t now, float dt) {
  if (stage < 1) return;
  // sky
  if (skyKind >= 0) { if (since(now, skyStart) > 6500) endSky(); }
  else if (now >= nextSkyCheck) {
    nextSkyCheck = now + 1000;
    if (lWeather != 3) {
      float mins = (place == 7 ? HELI_MIN_DRUM : HELI_MIN_NORMAL) * (lTint == 2 ? 2 : 1);
      if (rnd(10000) < (uint32_t)(10000.0f / (mins * 60))) startSky(now, pickHeli());
      else if (!inDen() && lTint < 2 && rnd(10000) < (uint32_t)(10000.0f / (30 * 60))) startSky(now, placeHasRiver(place) && rnd(2) ? 4 : 3);
      else if (!inDen() && lTint == 2 && (place == 5 || place == 11 || place == 12 || place == 13) && lWeather != 1 && lWeather != 3 && lWeather != 4
               && (dr(45, 0) % 2) == 0 && rnd(10000) < (uint32_t)(10000.0f / (90 * 60))) startSky(now, 5);   // a UFO over Thompson Park
    }
  }
  // people
  if (evKind >= 0) { if (since(now, evStart) > evDur) endPeople(); }
  else if (now >= nextPeopleCheck) {
    nextPeopleCheck = now + 1000;
    if (peopleHere()) {
      float mins = PEOPLE_MIN * (crowd == 0 ? 3.0f : crowd == 2 ? 0.6f : crowd == 3 ? 0.35f : 1.0f) * 3.0f / placePeopleWeight(place);
      if (rnd(10000) < (uint32_t)(10000.0f / (mins * 60))) startPeople(now);
    }
  }
  // explainers wait until nothing is happening
  if (skyKind < 0 && evKind < 0)
    for (int i = 0; i < NEX; i++) if (pendEx[i]) { pendEx[i] = false; explainOnce(i); break; }
}
void drawSkyEvent(uint32_t now) {
  if (skyKind < 0) return;
  float p = clampf(since(now, skyStart) / 6500.0f, 0, 1);
  int x = evDir > 0 ? (int)(p * (SCW + 120)) - 60 : SCW + 60 - (int)(p * (SCW + 120));
  int y = ST + 22 + (skyKind == 2 ? 6 : 0);
  heliNight = true;
  if (skyKind == 0) { drawApache(x, y, evDir, now); if (skyPair) drawApache(x - evDir * 34, y + 12, evDir, now); }
  else if (skyKind == 1) drawBlackHawk(x, y, evDir, now);
  else if (skyKind == 2) drawChinook(x, y, evDir, now, place == 7 && (skyStart % 2));
  else if (skyKind == 3) drawFalcon(x, y - 6 + (int)(sinf(p * 9) * 4), now);
  else if (skyKind == 5) drawUFO(SCW / 2 + (int)(sinf(p * 6.28f) * SCW / 3), y + (int)(sinf(p * 12.5f) * 6), now);
  else drawEagle(x, y - 4, now);
  heliNight = false;
}
int trailEvX(uint32_t now) {                            // where the trail visitor is right now
  float p = clampf(since(now, evStart) / (float)imax(1, (int)evDur), 0, 1);
  int span = SCW + 100;
  return evDir > 0 ? (int)(p * span) - 50 : SCW + 50 - (int)(p * span);
}
void drawTrailEvent(uint32_t now) {
  if (evKind < 0) return;
  float p = clampf(since(now, evStart) / (float)imax(1, (int)evDur), 0, 1);
  int span = SCW + 100;
  int x = evDir > 0 ? (int)(p * span) - 50 : SCW + 50 - (int)(p * span);
  int ph = (now / 140) % 2, gy = G + 2;
  switch (evKind) {
    case 1: drawJogger(x, gy, ph, rgb(220, 80, 80)); if (evOpt == 2 && p > 0.45f) for (int i = 0; i < 3; i++) cv.fillRect((int)sqX + 14 + i * 4, G - 2, 2, 2, C_NUTL); break;
    case 2: drawWalkerDog(x, gy, ph, evDir); if (evOpt == 3 && fabsf(x - sqX) < 40) drawBubble(x + evDir * 16, G - 22, "woof!"); break;
    case 3: drawBiker(x, gy, evDir, rgb(240, 200, 40)); break;
    case 4: drawKidScooter(x, gy, evDir); if (evOpt == 4 && fabsf(x - sqX) < 50) drawBubble(x, G - 30, "hi!"); break;
    case 5: drawFisherman(SCW - 40, G - 14, now); if (p > 0.6f && p < 0.75f) drawFishJump(SCW - 12, G - 36, (p - 0.6f) / 0.15f); break;
    case 6: for (int i = 0; i < 5; i++) drawSoldier(x - evDir * i * 12, gy, (ph + i) % 2, snowGround);
            if (p > 0.3f && p < 0.55f) drawBubble(x, G - 42, "Climb to Glory!");
            break;
    case 7: drawSkier(x, gy, ph); break;
    case 8: { int o = evOpt2 / 100, h = (evOpt2 / 10) % 10, b = evOpt2 % 10;
              drawShxpBike(x, gy, evDir, h, o, b, now); break; }
    case 9: { int o = evOpt2 / 100, h = (evOpt2 / 10) % 10; shxpWalk(x, gy, ph, h, o); break; }
    case 10: { int o = evOpt2 / 100, h = (evOpt2 / 10) % 10; drawShxpBike(x, gy, evDir, h, o, 0, now);
               if (p > 0.25f && p < 0.6f) drawBubble(x, G - 62, "Oh no! Gotta get home!"); break; }
    case 11: { int gx = (p < 0.5f) ? x : (evDir > 0 ? SCW / 2 + 40 : SCW / 2 - 40); if (p > 0.75f) gx = x; drawGiantSquirrel(gx, gy, now); break; }
    case 12: { int gx = (p < 0.45f || p > 0.8f) ? x : SCW / 2 + 40; drawBuckTooth(gx, gy, now); break; }
    case 13: for (int i = 0; i < 2; i++) { float f = fmodf(p * 2 + i * 0.5f, 1.0f); drawSledKid(SCW - 20 - (int)(f * (SCW - 40)), G - 40 + (int)(f * 34)); } break;
    case 14: cv.fillEllipse(x, G - 34, 14, 3, rgb(230, 120, 40)); cv.fillCircle(x, G - 40, 3, rgb(220, 170, 130));
             cv.drawLine(x - 10, G - 44 + ph * 4, x + 10, G - 36 - ph * 4, rgb(80, 80, 80)); break;
  }
}
// the squirrel's reaction while something passes
void reactToEvents(uint32_t now) {
  int top = petTop(), x = (int)sqX;
  if (skyKind >= 0 && skyKind <= 2 && since(now, skyStart) > 1500 && since(now, skyStart) < 4500) {
    if (skyKind == 0 && funzzy()) drawBubble(x, top - 6, "Nutty's favorite!");
    else if ((now / 300) % 2) textAt("!", x - 3, top - 10, 2, C_RED);
  }
  if (evKind < 0) return;
  float p = since(now, evStart) / (float)imax(1, (int)evDur);
  if (evKind == 6 && p > 0.55f && p < 0.8f) drawBubble(x, top - 6, "To the top!");
  else if (evKind == 8 && evOpt == 1 && p > 0.35f && p < 0.65f) {
    char b[24]; snprintf(b, sizeof(b), "%s", W_OOPS()); drawBubble(x, top - 6, b);
    cv.fillRoundRect(x + 16, G - 6, 8, 4, 1, rgb(230, 190, 90));       // the dropped pizza crust
  } else if (evKind == 8 && p > 0.4f && p < 0.6f && evOpt != 1) drawBubble(x, top - 6, "Chestnut!");
  else if (evKind == 11 && p > 0.45f && p < 0.6f) drawBubble(x, top - 6, "?!");
  else if (evKind == 11 && p > 0.6f && p < 0.75f && funzzy()) drawBubble(x, top - 6, "Funs-see?");
  else if (evKind == 12 && p > 0.5f && p < 0.65f) drawBubble(x, top - 6, "Whooopsies!");
  else if (evKind == 2 && evOpt == 3 && p > 0.4f && p < 0.6f) drawBubble(x, top - 6, "chuk-chuk!");
  else if (evKind == 3 && fabsf(sqX - (since(now, evStart) / (float)evDur) * SCW) < 40) drawBubble(x, top - 6, "!");
}
// ============================================================ SHAKE SURPRISE DRAWING
void drawShakeEvent(uint32_t now) {
  float p = clampf((float)since(now, modeStart) / 2400.0f, 0, 1);
  int x = (int)sqX, top = G - (stage == 1 ? 30 : stage == 2 ? 40 : 48);
  switch (shakeEv) {
    case 0: {                                            // acorn bonks the head
      if (p < 0.4f) { drawPet(x, G, now, 0, 1, 0); drawSmallAcorn(x, ST + (int)((top - ST) * (p / 0.4f)), C_NUT); }
      else {
        drawPet(x, G, now, 0, 1, p < 0.5f ? 3 : 0);
        drawSmallAcorn(x + 14 + (int)((p - 0.4f) * 30), top - 10 + (int)((p - 0.4f) * (p - 0.4f) * 160), C_NUT);
        for (int i = 0; i < 3; i++) drawSparkle(x + (int)(cosf(now * 0.008f + i * 2.1f) * 14), top - 8 + (int)(sinf(now * 0.008f + i * 2.1f) * 4), 2, C_GOLD);
      }
      break;
    }
    case 1:                                              // shower of leaves
      drawPet(x, G, now, 4, 0, 0);
      for (int i = 0; i < 9; i++) {
        int lx = (i * 31 + 9) % imax(20, SCW - 5) + (int)(sinf(now * 0.004f + i) * 5);
        int ly = ST + ((int)(p * 260) + i * 37) % imax(20, G - ST);
        drawLeaf(lx, ly, (i % 3 == 0) ? C_MAPLE2 : (i % 3 == 1) ? C_LEAF2 : C_LEAF1);
      }
      break;
    case 2:                                              // chipmunk darts across
      drawPet(x, G, now, 0, 1, 0);
      drawChip((int)(p * (SCW + 55)) - 30, G + 4, (now / 80) % 2 * 2);
      break;
    case 3:                                              // blue jay swoops and squawks
      drawPet(x, G, now, 0, 1, 0);
      drawBird((int)(p * (SCW + 55)) - 25, top - 14 + (int)(sinf(p * 3.14f) * 22), (now / 100) % 2, C_JAY, rgb(40, 80, 170));
      break;
    case 4: {                                            // another squirrel peeks out
      int peek = (int)(sinf(p * 3.1416f) * 26);
      drawOtherSquirrel(SCW + 18 - peek, G - 4, now, (fur + 1) % 3, 0, 0);
      drawPet(x > SCW - 55 ? SCW - 75 : x, G, now, 0, 0, 0);
      break;
    }
    case 5: {                                            // dizzy tumble
      int arc = (int)(fabsf(sinf(p * 6.28f)) * 14 * (1 - p));
      drawPet(x + (int)(sinf(p * 12.0f) * 6 * (1 - p)), G, now, p < 0.7f ? 4 : 0, 1, arc);
      for (int i = 0; i < 3; i++) drawSparkle(x + (int)(cosf(now * 0.01f + i * 2.1f) * 16), top - 8 + (int)(sinf(now * 0.01f + i * 2.1f) * 4), 2, TFT_WHITE);
      break;
    }
    case 6: {                                            // chickadee lands on the head
      drawPet(x, G, now, 0, 0, 0);
      int by = (p < 0.3f) ? ST + (int)((top - 6 - ST) * (p / 0.3f)) : top - 6;
      int bx = (p > 0.85f) ? x + (int)((p - 0.85f) * 400) : x;
      drawBird(bx, by, (p < 0.3f || p > 0.85f) ? (now / 90) % 2 : 0, rgb(200, 200, 205), rgb(60, 60, 70));
      cv.fillCircle(bx + 7, by - 3, 2, TFT_BLACK);
      break;
    }
    default: {                                           // a nut pops out of the ground
      int nx = x > SCW / 2 ? x - 36 : x + 36;
      cv.fillEllipse(nx, G + 1, 7, 3, T(C_TRUNKD));
      drawSmallAcorn(nx, G - 4 - (int)(sinf(clampf(p * 1.4f, 0, 1) * 3.1416f) * 26), C_NUT);
      drawPet(x, G, now, p > 0.5f ? 4 : 0, 0, 0);
      break;
    }
  }
}

// ============================================================ ACTIVITIES
void startMode(int m, uint32_t ms) { mode = m; modeStart = nowMs(); modeEnd = modeStart + ms; }
void goMain() {
  mode = M_MAIN; modeStart = nowMs(); lastInput = modeStart; barsHidden = false;
  if (cardN > 0) { mode = M_CARD; cardPage = 0; }       // cards that waited show now
}
void registerPlay() {
  noPlaySec = 0;
  if (hyperLeft > 0) { hyperLeft = 0; toast("$ is all sqiggled out."); }
}
int pickVariant(int kind, int count) {
  int v = (int)rnd(count);
  if (v == lastVar[kind]) v = (v + 1) % count;
  lastVar[kind] = v;
  return v;
}
void setReward(const char* main, int dh, int dp, int dc, int de) {
  strncpy(rewardMain, main, sizeof(rewardMain) - 1); rewardMain[sizeof(rewardMain) - 1] = 0;
  rewardD[0] = dh; rewardD[1] = dp; rewardD[2] = dc; rewardD[3] = de;
}
void beginAct(int kind, uint32_t dur, int placeHint) {
  actKind = kind;
  if (inDen() && !actDigOk) actPlace = -1;                   // inside the den (snowed in, or home when the lamp is on)
  else if (kind <= 2) actPlace = place;                      // Feed, Clean, Rest happen RIGHT WHERE HE IS (#24, 12/4)
  else if (placeHint >= 0 && (stage >= 3 || youngPlace(placeHint))) actPlace = placeHint;   // Explore travels
  else actPlace = pickPlace(lastActPlace);
  lastActPlace = actPlace;
  actSeed = esp_random();
  actDur = dur;
  actHyper = false;
  takeSnapshot();                                            // nothing in the scene changes mid-activity
  int pct = (actPlace == 7) ? HELI_ACT_DRUM : HELI_ACT_PCT;
  actHeli = actPlace >= 0 && snapWeather != 3 && (int)rnd(100) < pct;
  actHeliKind = pickHeli();
  startMode(M_ACT, dur + 2500);
}

void doFeed() {
  if (hunger >= 95) { PLAY(J_NO); toast("Too full! $ can't eat another bite."); return; }
  actDig = false; actDigOk = false;
  if (snowedIn) {                                            // winter: eat from the stash
    int gain = nuts > 0 ? 25 : 10;
    if (nuts > 0) nuts--;
    hunger = clampf(hunger + gain, 0, 100);
    actVar = nuts >= 0 && gain == 25 ? 5 : 6;
    char m[24]; snprintf(m, sizeof(m), "+%d Hunger", gain);
    setReward(m, gain, 0, 0, 0);
    PLAY(J_FEED);
    beginAct(0, 2600, -1);
    return;
  }
  hunger = clampf(hunger + 25, 0, 100);
  happy  = clampf(happy + 5, 0, 100);
  energy = clampf(energy - 3, 0, 100);
  actVar = pickVariant(0, 5);
  setReward("+25 Hunger", 25, 5, 0, -3);
  PLAY(J_FEED);
  beginAct(0, 2600, actVar == 1 ? 1 : -1);
}
void doClean() {
  if (isHyper()) { PLAY(J_NO); toast("Too wiggly!"); return; }
  if (cleanS >= 95) { PLAY(J_NO); toast("Spotless!"); return; }
  actDig = false; actDigOk = false;
  cleanS = clampf(cleanS + 30, 0, 100);
  happy  = clampf(happy + 5, 0, 100);
  noPlaySec = imax(0, (int)(noPlaySec - CLEAN_ATTENTION_S * paceMul()));
  actVar = inDen() ? (4 + (int)rnd(2)) : pickVariant(1, 4);
  setReward("+30 Clean", 0, 5, 30, 0);
  PLAY(J_CLEAN);
  beginAct(1, 2600, actVar == 1 ? 0 : -1);
}
int cozy() { return imin(100, fam.nestStuff * 6); }
void doRest(bool forced) {
  if (isHyper() && !forced) { PLAY(J_NO); toast("Not sleepy!"); return; }
  actDig = false; actDigOk = false;
  bool over = (energy >= 90) && !forced;
  int gain = ((lTint == 2) ? 50 : 35) + cozy() / 10;
  energy = clampf(energy + gain, 0, 100);
  hunger = clampf(hunger - 4, 0, 100);
  actVar = inDen() ? 4 : (lTint == 2) ? 3 : pickVariant(2, 3);
  char m[24]; snprintf(m, sizeof(m), "+%d Energy", gain);
  setReward(m, -4, 0, 0, gain);
  PLAY(J_REST);
  beginAct(2, 3000, -1);
  actHyper = over;
}

// ---- Explore stories.  $ name  ^ he/she  ~ his/her  @ him/her
// cat: 0 nothing, 1 +1 nut, 2 +2 or +3, 3 loses nuts, 4 big stash, 5 golden acorn
// actor: 0 none 1 chipmunk 2 two chipmunks 3 other squirrel 4 blue jay 5 deer 6 heron 7 beaver 8 hawk
//        9 rain 10 owl 11 flying squirrel 12 red squirrel 13 gold 14 digging 15 two Apaches 16 Chinook+load
//        17 soldiers 18 kayak 19 old sign 20 turtles 21 stone wall 22 fisherman 23 falcon+Black Hawk
//        24 kid in a helmet 25 snowman 26 snow angel 27 sled hill 28 snowdrift 29 tunnel 30 fish jump
// flags: 1 adult only 2 night only 4 rain only 8 melt/dug-out snow only 16 indoor (dig failed)
struct Story { const char* text; int8_t cat; int8_t delta; uint8_t actor; uint8_t flags;
               int8_t hap; int8_t ene; int8_t cln; int8_t pl; };
static const Story STORIES[] = {
  {"$ chased a chipmunk. It dove down a hole and popped up ten feet away!", 0, 0,  1, 0, 20, 18,  -8, -1},
  {"$ chased two chipmunks. They split up and ^ lost them both!",           0, 0,  2, 0, 20, 22, -10, -1},
  {"$ ran up a tree and back down, just because.",                          0, 0,  0, 0, 15, 12,  -4,  2},
  {"$ buried a nut by a maple for later.",                                  0, 0, 14, 0, 12, 10, -12,  2},
  {"$ found an acorn beside a rock.",                                       1, 1,  0, 0, 15,  8,  -4,  0},
  {"$ found a nut under the trail bench.",                                  1, 1,  0, 0, 15,  8,  -3,  1},
  {"$ dug up a nut another squirrel hid.",                                  1, 1, 14, 0, 16, 10, -12, -1},
  {"$ dug up the nut ^ buried earlier.",                                    1, 1, 14, 0, 16, 10, -12,  2},
  {"$ found acorns under the old oak.",                                     2, 2,  0, 0, 18, 12,  -6,  2},
  {"A blue jay swooped in and stole a nut!",                                3, -1, 4, 0,  8, 10,  -4, -1},
  {"$ forgot where ^ buried ~ nuts. Just like Nutty!",                      3, -2, 14, 0, 8, 14, -14, -1},
  {"$ joined another squirrel chasing a chipmunk.",                         1, 1,  3, 1, 22, 20, -10, -1},
  {"$ chased another squirrel down the riverbank.",                         0, 0,  3, 1, 22, 22, -16,  0},
  {"A red squirrel scolded $ out of its pine tree.",                        0, 0, 12, 1, 10,  8,  -2,  3},
  {"$ watched a deer drink at the river.",                                  0, 0,  5, 1, 14,  5,  -2,  0},
  {"$ watched a great blue heron fishing.",                                 0, 0,  6, 1, 14,  5,  -2,  0},
  {"A beaver slapped its tail and $ jumped!",                               0, 0,  7, 1, 14,  8,  -6,  0},
  {"A hawk's shadow passed. $ hid under a log.",                            0, 0,  8, 1, 10, 12, -14, -1},
  {"A rain shower rinsed $ off.",                                           0, 0,  9, 5, 12, 10,  20, -1},
  {"An owl hooted and $ ran home!",                                         0, 0, 10, 3, 10, 18,  -6,  3},
  {"A flying squirrel glided overhead.",                                    0, 0, 11, 3, 16,  5,  -2,  3},
  {"$ found a big stash in a hollow log!",                                  4, 5,  0, 1, 22, 14, -12, -1},
  {"$ found the golden acorn!",                                             5, 10, 13, 1, 25, 10, -6, -1},
  // local life on the Black River Trail
  {"$ watched turtles sunning on a log. One plopped into the river!",       0, 0, 20, 0, 16,  6,  -2,  0},
  {"A smallmouth bass jumped right out of the Black River!",                0, 0, 30, 0, 16,  6,  -2,  6},
  {"$ watched a kayak bounce down the rapids!",                             0, 0, 18, 0, 16,  8,  -4,  4},
  {"$ found an old sign. This land was once called Pine Camp!",             0, 0, 19, 1, 14,  8,  -4,  7},
  {"$ heard soldiers call out \"Climb to Glory!\" and answered \"To the top!\"", 0, 0, 17, 0, 18, 10, -4,  7},
  {"Two Apaches flew so low ~ tail fluffed up!",                            0, 0, 15, 0, 18,  8,  -2,  7},
  {"$ saw a Chinook carry a truck over the river!",                         0, 0, 16, 1, 18,  8,  -2,  7},
  {"A falcon and a Knighthawk flew side by side!",                          0, 0, 23, 1, 16,  6,  -2,  7},
  {"$ climbed the stone wall at Thompson Park and saw the whole city!",     0, 0, 21, 0, 18, 12,  -6,  5},
  {"$ found the Honor the Mountain monument at Thompson Park and stood up tall!", 0, 0, 21, 1, 16, 10, -4, 5},
  {"A kid rode by in a shiny helmet. $ gave a thumbs up!",                  0, 0, 24, 0, 14,  6,  -2,  1},
  {"$ watched a fisherman reel in a fish!",                                 0, 0, 22, 0, 14,  6,  -2,  6},
  {"$ found an acorn with Nutty's tooth marks on it!",                      1, 1,  0, 0, 18,  8,  -4, -1},
  {"An old squirrel told $ a story about the legendary Nutty.",             0, 0,  3, 0, 16,  6,  -2, -1},
  {"Long ago, 10th Mountain soldiers were ski troopers. $ tried skiing on a leaf!", 0, 0, 0, 1, 18, 12, -6, 5},
  {"No Squirrel Hunter XP on the trail today. He's probably flying his Apache!", 0, 0, 9, 4, 12, 8, 10, 1},
  // Version 1.0: places from Squirrel Hunter XP's photos (flags 32 warm months, 64 grey whiskers, 128 summer)
  {"$ begged at the Poors Island picnic tables. A family shared a cracker!",  1, 1, 31, 32, 18,  6,  -4,  8},
  {"$ watched turtles sunning on the logs in the Poors Island pond.",       0, 0, 20, 32, 16,  5,  -2,  8},
  {"$ found an acorn in the marsh grass on Poors Island.",                  1, 1,  0, 0, 15,  8,  -4,  8},
  {"$ watched the white water from the deck at Maggie's on the River!",    0, 0,  0, 0, 16,  6,  -2,  4},
  {"$ ran laps around the gazebo in the downtown square!",                  0, 0,  0, 0, 18, 14,  -4,  9},
  {"$ watched the flag wave by the monument in the downtown square.",       0, 0,  0, 0, 14,  5,  -2,  9},
  {"$ saw grown-ups go into a store downtown and smelled a funny puff of smoke. Not for little squirrels!", 0, 0, 0, 64, 10, 5, -2, 9},
  {"$ sat on a bench at Midtown Towers with the other grey whiskers, soaking up the sun.", 0, 0, 34, 64, 18, 2, -1, 10},
  {"The old squirrels at Midtown Towers told $ stories about the good old days.", 0, 0, 34, 64, 18, 2, -1, 10},
  {"$ found a nut by the flower beds at Midtown Towers.",                   1, 1,  0, 1, 15,  6,  -3, 10},
  {"$ climbed the stone gazebo at the overlook and saw all of Watertown!", 0, 0,  0, 1, 18, 12,  -4, 11},
  {"$ zoomed down the big sled hill at Thompson Park on a leaf!",          0, 0,  0, 32, 20, 16,  -6, 12},
  {"$ found Watertown's Area 51 sign. The Thompson Park Vortex! Spooky...", 0, 0,  0, 1, 16,  8,  -3, 13},
  {"$ peeked through the gate at Zoo New York and saw a Roosevelt elk!",   0, 0, 33, 1, 18,  6,  -2, 14},
  {"$ heard the zoo's bald eagle call from the Zoo New York gate.",         0, 0,  0, 1, 16,  5,  -2, 14},
  {"Kids ran through the splash pad at Thompson Park and $ got splashed!", 0, 0, 32, 128, 20, 8, 15,  5},
  {"$ watched kids on the playground by the blue water tower.",            0, 0,  0, 32, 14,  6,  -2,  5},
  // the Black River Trail spots
  {"$ stayed close to the tree line at the Ambush Spot. Out in the open field, a hawk can see you!", 0, 0, 8, 1, 14, 10, -3, 15},
  {"$ found corn kernels at the edge of the Ambush Spot field!",          1, 1,  0, 33, 16,  6,  -4, 15},
  {"An Apache flew low over the Ambush Spot. From up high it sees the whole open field, just like a hawk! $ stayed in the tree line.", 0, 0, 8, 1, 14, 8, -3, 15},
  {"A hawk circled over the Ambush Spot cornfield. $ froze under the brush until it flew away. Out in the open, anything up high can see you!", 0, 0, 8, 1, 12, 10, -4, 15},
  {"$ begged crumbs under the old picnic table at the spot on the trail.", 1, 1, 31, 0, 16, 6, -3, 19},
  {"$ napped under the big old tree at the spot on the trail.",           0, 0,  0, 33, 14,  2, -1, 19},
  {"$ hopped up on the big flat boulder at the spot on the trail and watched the walkers go by.", 0, 0, 0, 33, 16, 8, -2, 19},
  {"$ looked out over the Black River from the river overlook, under the big hemlock.", 0, 0, 0, 0, 16, 5, -1, 20},
  {"$ spotted a heron in the marsh grass below the river overlook.",      0, 0,  0, 33, 15, 5, -2, 20},
  {"$ watched the Canada geese paddle past the Ambush Spot fishing spot.", 0, 0,  0, 1, 16,  5,  -2, 16},
  {"$ found crumbs under the picnic table at the trail rest stop.",       1, 1,  0, 33, 15,  6,  -3, 17},
  {"$ saw the DANGER sign at the rest stop: fast water! Stay inside the fence.", 0, 0, 0, 1, 12, 4, -1, 17},
  {"$ hopped from rock to rock at the Black River Trail fishing spot.",   0, 0,  0, 33, 18, 12,  -5, 18},
  {"$ watched a fish jump at the Black River Trail fishing spot!",        0, 0, 30, 33, 16,  5,  -2, 18},
  // snow adventures (melt days, or after digging out)
  {"$ built a snowman with an acorn nose!",                                 0, 0, 25, 8, 22, 14, -4, -1},
  {"$ made a snow angel!",                                                  0, 0, 26, 8, 20, 10, -6, -1},
  {"$ tail-sledded down the big hill at Thompson Park! %",                  0, 0, 27, 8, 24, 16, -6,  5},
  {"$ dove into a snowdrift. Only ~ tail stuck out!",                       0, 0, 28, 8, 20, 12, -8, -1},
  {"$ found a nut frozen under the snow!",                                  1, 1, 28, 8, 16, 10, -6, -1},
  // dig failed: inside
  {"Too much snow! $ tunneled around under the snow instead.",              0, 0, 29, 16, 14, 10, -6, -1},
  {"$ tunneled under the snow and found a buried nut!",                     1, 1, 29, 16, 16, 10, -8, -1},
};
static const int STORY_N = sizeof(STORIES) / sizeof(STORIES[0]);
const int STORY_DIG_FAIL = STORY_N - 2;

void storyText(int idx, char* out, int cap) {
  char tmp[200];
  const char* src = STORIES[idx].text;
  int n = 0;
  for (const char* p = src; *p && n < (int)sizeof(tmp) - 12; p++) {
    if (*p == '%') { const char* w = W_WEE(); while (*w) tmp[n++] = *w++; }
    else tmp[n++] = *p;
  }
  tmp[n] = 0;
  fillText(tmp, out, cap);
}
bool storyOK(int i, bool snowOut, bool indoor) {
  const Story& s = STORIES[i];
  bool raining = lWeather == 1 || lWeather == 3;
  if ((s.flags & 1) && stage < 3) return false;
  if ((s.flags & 32) && (lSeason == 3 || snowGround)) return false;
  if ((s.flags & 64) && !isElder()) return false;
  if ((s.flags & 128) && (lSeason != 1 || snowGround || raining || lTint == 2)) return false;
  if (stage <= 2 && s.pl >= 0 && !youngPlace(s.pl)) return false;   // little ones stay close to home
  if (s.pl == 14 && lTint == 2) return false;                        // the zoo is closed at night
  if ((s.flags & 2) && lTint != 2) return false;
  if ((s.flags & 4) && !raining) return false;
  if (((s.flags & 8) != 0) != snowOut) return false;
  if (((s.flags & 16) != 0) != indoor) return false;
  if (i == 3 && buriedNut) return false;
  if ((i == 7 || i == 10) && !buriedNut) return false;
  if (s.actor == 9 && !raining) return false;
  if (s.actor >= 15 && s.actor <= 17 && snapSnow) return false;
  return true;
}
void pickStory(bool snowOut, bool indoor) {
  int r = (int)rnd(100), cat;
  if (r < 30) cat = 0; else if (r < 62) cat = 1; else if (r < 85) cat = 2;
  else if (r < 95) cat = 3; else if (r < 98) cat = 4; else cat = 5;
  if (stage < 3 && cat >= 4) cat = 2;
  if (cat == 3 && nuts < 2) cat = 0;
  int cand[STORY_N], n = 0;
  for (int pass = 0; pass < 3 && n == 0; pass++)
    for (int i = 0; i < STORY_N; i++) {
      if (!storyOK(i, snowOut, indoor)) continue;
      int c = STORIES[i].cat;
      if (pass == 0 && c != cat) continue;
      if (pass == 1 && c > cat) continue;
      cand[n++] = i;
    }
  storyIdx = (n > 0) ? cand[rnd(n)] : 2;
  const Story& s = STORIES[storyIdx];
  storyNuts = s.delta;
  if (s.cat == 2) storyNuts = (stage < 3) ? 2 : 2 + (int)rnd(2);
  if (storyIdx == 3) buriedNut = true;
  if (storyIdx == 7 || storyIdx == 10) buriedNut = false;
}
void doExplore() {
  if (stage < 2) { PLAY(J_NO); toast("Too little to explore."); return; }
  if (energy < 15) { PLAY(J_NO); toast("Too tired!"); return; }
  if (hunger < 10) { PLAY(J_NO); toast("Too hungry!"); return; }
  bool snowOut = false, indoor = false;
  actDig = false; actDigOk = false;
  if (snowedIn) {                                            // winter: try to dig out!
    actDig = true;
    int pct = 16 + pet.digFails * 8 + (difficulty == 0 ? 6 : difficulty == 2 ? -5 : 0);
    actDigOk = (int)rnd(100) < pct;
    if (actDigOk) { pet.digFails = 0; snowOut = true; jAdd(J_DIGOUT); }
    else { pet.digFails++; indoor = true; }
  } else {
    if (stage == 2 && lTint != 0) { PLAY(J_NO); toast("The lamp is on. Time to stay home."); return; }
    snowOut = meltDay;
  }
  pickStory(snowOut, indoor);
  const Story& st = STORIES[storyIdx];
  if (storyNuts < 0) { nuts = imax(0, nuts + storyNuts); saveGame(); }   // a loss is final, even if the power goes off
  int hap = st.hap, ene = st.ene, cln = st.cln;
  if (stage == 2) { ene = (ene * 3 + 3) / 4; if (cln < 0) cln = (cln * 3 - 3) / 4; }
  if (isElder()) ene = ene * 5 / 4;
  happy  = clampf(happy + hap, 0, 100);
  energy = clampf(energy - ene, 0, 100);
  hunger = clampf(hunger - 5, 0, 100);
  cleanS = clampf(cleanS + cln, 0, 100);
  char m[24]; snprintf(m, sizeof(m), "+%d Happy", hap);
  setReward(m, -5, hap, cln, -ene);
  PLAY(J_EXPLORE);
  beginAct(3, (stage == 2 ? 5000 : 6000) + (actDig ? 1500 : 0), st.pl);
}

// how the squirrel moves once the story shows: 0 watch/meet, 1 dig/find, 2 run/chase
int storyMotion(int idx) {
  const Story& st = STORIES[idx];
  const char* t = st.text;
  if (strstr(t, "chase") || strstr(t, " ran ") || strstr(t, "sledded") || strstr(t, "rode") || strstr(t, "zoom") || strstr(t, "Kids ran")) return 2;
  if (st.actor == 1 || st.actor == 2 || st.actor == 8 || st.actor == 27) return 2;
  if (st.actor == 14 || st.actor == 29 || strstr(t, "dug") || strstr(t, "found") || strstr(t, "buried")) return 1;
  return 0;
}
// nest finds: decided by destiny, a couple a day at most. Returns item (0..11 treasure, 100+ stuff) or -1
int findNest() {
  capCheck();
  uint32_t r = dr(30, pet.findIdx++);
  int item;
  if (r % 100 < 40) {                       // a treasure for the den shelf (heirloom)
    int t = (int)((r >> 8) % NNEST);
    if (lSeason == 3 && (r >> 16) % 2) t = 2;            // lost mittens in winter
    if (lSeason == 0 && (r >> 17) % 3 == 0) t = 11;      // robin's egg shell in spring
    if ((fam.nestTreasure >> t) & 1) { fam.nestStuff++; item = 100 + (int)((r >> 4) % 6); }
    else { fam.nestTreasure |= (1 << t); item = t; }
  } else { fam.nestStuff++; item = 100 + (int)((r >> 4) % 6); }
  return item;
}
void queueTip(int lesson) {                 // one safety tip, like a loading-screen tip
  int cand[NTIPS], n = 0, fresh = 0;
  for (int pass = 0; pass < 2 && n == 0; pass++)
    for (int i = 0; i < NTIPS; i++) {
      if (lesson != 255 && TIPS[i].lesson != lesson) continue;
      bool found = (fam.tipFound[i / 8] >> (i % 8)) & 1;
      if (pass == 0 && found) continue;
      cand[n++] = i;
    }
  if (n == 0) return;
  (void)fresh;
  int i = cand[rnd(n)];
  fam.tipFound[i / 8] |= (1 << (i % 8));
  char title[30];
  snprintf(title, sizeof(title), "Trail Tip: %s", LESSONS[TIPS[i].lesson]);
  queueCard(title, TIPS[i].text, "", 6, 40 + TIPS[i].lesson);   // a picture that matches the tip
}

void finishAct() {
  useLiveScene();
  goMain();
  if (actKind == 3) {
    registerPlay();
    const Story& st = STORIES[storyIdx];
    int got = 0;
    if (storyNuts > 0) got = addNuts(storyNuts, st.cat >= 4);
    else if (storyNuts < 0) got = storyNuts;                  // already taken when the trip began
    if (st.cat == 5) jAdd(J_GOLDACORN);
    if (st.cat == 4) jAdd(J_STASH);
    if (st.actor == 31) jAdd(J_PICNIC);
    if (st.actor == 32) jAdd(J_SPLASHPAD);
    if (st.actor == 34) jAdd(J_GREYS);
    if (st.pl == 14) jAdd(J_ZOO);
    if (st.pl == 9 && strstr(st.text, "gazebo")) jAdd(J_GAZEBO);
    if (st.pl == 13) { jAdd(J_AREA51); pendEx[EX_AREA51] = true; }
    notePlaceVisit(actPlace);
    if (!snowedIn || actDigOk) { place = actPlace >= 0 ? actPlace : pickPlace(place); sceneSeed = esp_random(); }   // he stays where the story happened
    char story[200], result[40];
    storyText(storyIdx, story, sizeof(story));
    if (got > 0)      snprintf(result, sizeof(result), "+%d nut%s", got, got == 1 ? "" : "s");
    else if (got < 0) snprintf(result, sizeof(result), "%d nut%s", got, got == -1 ? "" : "s");
    else if (storyNuts > 0) snprintf(result, sizeof(result), "Pockets full today");
    else              snprintf(result, sizeof(result), "No nuts this time");
    if (st.cat == 5) PLAY(J_GOLD);
    int pic = (st.actor >= 15 && st.actor <= 17) || st.actor == 23 ? 4 : (st.actor >= 25 && st.actor <= 29) ? 6 :
              st.cat >= 4 ? 3 : (st.pl == 0 || st.pl == 4 || st.pl == 6 || st.actor == 20 || st.actor == 30) ? 2 : 1;
    const char* title = actDig ? (actDigOk ? "Dug out!" : "Snowed in") : st.cat == 5 ? "Golden acorn!" : st.cat == 3 ? W_OOPS() : "Trail news";
    queueCard(title, story, result, st.cat == 5 || st.cat == 4 ? 2 : st.cat == 3 ? 3 : 0, pic);
    if (!actDig) checkVortex(actPlace);
    // nest find (a couple a day)
    if (nestFindToday < 2 && (int)(dr(33, pet.findIdx) % 100) < 22) {
      int t = findNest();
      nestFindToday++; noteNestFind();
      char b[90]; b[0] = 0;
      if (t >= 0)
      snprintf(b, sizeof(b), "%s carried home %s for the nest.", petName(), t < 100 ? NEST_TREASURE[t] : NEST_STUFF[t - 100]);
      if (t >= 0) queueCard("Nest find!", b, t < 100 ? "New treasure for the den" : "The nest is cozier", 0, 7);
    }
    if (stage >= 2 && (int)(dr(12, pet.learnIdx * 7 + worldDay()) % 100) < 12) tryLearn("On the trail,");
    if ((int)rnd(100) < 15) queueTip(255);
    saveGame();
    return;
  }
  if (actKind == 2 && actHyper) {
    hyperLeft = HYPER_S * paceMul();
    hyperTroubleT = 0;
    saveGame();
    queueCard("Hyper!", "Too much sleep! Go play to burn it off.", "", 3, 0);
    return;
  }
  saveGame();
  goMain();
}
void hyperTrouble() {
  switch (rnd(5)) {
    case 0: if (nuts >= 2) { nuts -= 2; toast("Ooopsies! $ spilled 2 nuts."); break; }
    // fall through
    case 1: cleanS = clampf(cleanS - 20, 0, 100); toast("$ kicked leaves all over!"); break;
    case 2: cleanS = clampf(cleanS - 10, 0, 100); toast("$ came back covered in burrs."); break;
    case 3: PLAY(J_CHATTER); PLAYQ(J_CHATTER); toast("$ will not stop chattering!"); break;
    default: hunger = clampf(hunger - 10, 0, 100); toast("$ ate way too fast."); break;
  }
}

// ============================================================ HATCHING
void tapAcorn() {
  hatchTaps++;
  tapTime = nowMs();
  lastInput = tapTime;
  if (hatchTaps < HATCH_TAPS) PLAY(J_TAP);
  else { hatchSnd = false; startMode(M_HATCH, 3800); }
}
int firstGame() { for (int g = 0; g < NG; g++) if (knows(g)) return g; return 0; }
void finishHatch() {
  goMain();                              // leave the hatch screen first, then the birth card shows
  stage = 1; growSec = 0; ageSec = 0; noPlaySec = 0;
  happy = 80; energy = 90; hunger = 70; cleanS = 80; health = 100;
  hatchTaps = 0;
  char b[230];
  bool honor = nameIdx == NAME_CHET || nameIdx == NAME_CHESSIE;
  if (honor) snprintf(b, sizeof(b), "Say hi to %s Nutty! Named after Chestnut, Squirrel Hunter XP's sidekick!\n%s %s born knowing %s %s!",
                      petName(), isGirl ? "She" : "He", "was", GAMES[firstGame()].line1, GAMES[firstGame()].line2);
  else snprintf(b, sizeof(b), "Say hi to %s Nutty!\n%s is a %s, generation %d.\n%s was born knowing %s %s!",
                petName(), isGirl ? "She" : "He", isGirl ? "girl" : "boy", fam.generation, isGirl ? "She" : "He",
                GAMES[firstGame()].line1, GAMES[firstGame()].line2);
  queueCard(isGirl ? "It's a girl!" : "It's a boy!", b, "", honor ? 2 : 4, 0);
  saveGame();
  saveCheckpoint();
}
void drawHatch(uint32_t now) {
  uint32_t tt = since(now, modeStart);
  setScene(0, isWideScreen() ? SCR_H - 16 : 170, SCR_H);
  if (snowedIn) drawDen(now, nuts, cozy()); else drawPlace(place, 0, now);
  int cx = SCR_W / 2;
  if (tt < 1400) {
    int amp = 2 + (int)(tt / 220), cy = G - 18;
    if (tt > 500) {
      int rr = (int)((tt - 500) / 18);
      for (int i = 0; i < 8; i++) {
        float a = i * 0.785f + tt * 0.002f;
        cv.drawLine(cx, cy, cx + (int)(cosf(a) * rr), cy + (int)(sinf(a) * rr), C_GLOW);
      }
    }
    drawAcorn(cx, G, now, 2, amp);
    if (tt > 1150) cv.fillCircle(cx, cy, (int)((tt - 1150) / 2), TFT_WHITE);
  } else {
    int u = (int)(tt - 1400);
    float f = u / 700.0f;
    int bounce = (f < 1.0f) ? (int)(fabsf(sinf(f * 6.2832f)) * 16.0f * (1.0f - f)) : 0;
    float s = (u > 600) ? 1.0f : u / 600.0f;
    drawNutHalf(cx, G, -1, -(int)(26 * s), (int)(6 * s));
    drawNutHalf(cx, G, 1, (int)(26 * s), (int)(6 * s));
    float cu = (u > 800) ? 1.0f : u / 800.0f;
    drawNutCap(cx + (int)(46 * cu), G - 36 - (int)(46.0f * sinf(cu * 3.1416f)) + (int)(26 * cu));
    setFur(fur);
    drawSquirrel(1, cx, G, now, 4, 0, bounce, 0);
    if (u < 1200) for (int i = 0; i < 6; i++) drawTwinkle(cx + (int)(cosf(i * 1.047f) * (14 + u / 12)), G - 20 + (int)(sinf(i * 1.047f) * (14 + u / 12)), now, i * 2, (i % 2) ? C_GOLD : TFT_WHITE);
  }
  if (hatchIsLegacy && fam.generation > 1) {
    char g[24]; snprintf(g, sizeof(g), "Generation %d", fam.generation);
    cv.fillRoundRect(SCR_W / 2 - 46, 4, 92, 14, 4, C_MENU);
    textC(g, 7, 1, C_GOLD);
  }
}

// ============================================================ DRAW: ACTIVITIES
void drawStump(int x, int gy) {
  cv.fillRect(x - 9, gy - 12, 18, 12, C_TRUNK);
  cv.fillEllipse(x, gy - 12, 9, 3, C_NUTL);
  cv.drawEllipse(x, gy - 12, 5, 1, C_TRUNKD);
}
void drawStatIcon(int which, int x, int y, uint16_t col) {   // 0 hunger acorn 1 happy heart 2 clean drop 3 energy bolt
  if (which == 0) { cv.fillCircle(x, y + 1, 3, col); cv.fillRect(x - 3, y - 3, 7, 3, col); }
  else if (which == 1) { cv.fillCircle(x - 2, y - 1, 2, col); cv.fillCircle(x + 2, y - 1, 2, col); cv.fillTriangle(x - 4, y, x + 4, y, x, y + 4, col); }
  else if (which == 2) { cv.fillCircle(x, y + 1, 3, col); cv.fillTriangle(x - 3, y, x + 3, y, x, y - 5, col); }
  else { cv.fillTriangle(x + 1, y - 5, x - 3, y + 1, x + 1, y + 1, col); cv.fillTriangle(x - 1, y - 1, x + 3, y - 1, x - 1, y + 5, col); }
}
void drawReward(uint32_t tt) {
  if (tt < actDur) return;
  float p = clampf((float)(tt - actDur) / 500.0f, 0, 1);
  bool w = isWideScreen();
  int bh = 40, y = (w ? 86 : 150) - (int)(p * (w ? 40 : 56));
  cv.fillRoundRect(6, y, SCR_W - 12, bh, 7, C_WOOD);
  cv.fillRoundRect(8, y + 2, SCR_W - 16, bh - 4, 6, C_MENU);
  textC(W_FUN(), y + 5, 1, C_GOLD);
  // stat changes with icons: green = up, red = down
  int n = 0; for (int i = 0; i < 4; i++) if (rewardD[i]) n++;
  int slot = 40, x0 = SCR_W / 2 - n * slot / 2 + 8, k = 0;
  static const int tORDER[4] = {0, 1, 2, 3};
  for (int j = 0; j < 4; j++) {
    int i = tORDER[j];
    if (!rewardD[i]) continue;
    int x = x0 + k * slot; k++;
    uint16_t c = rewardD[i] > 0 ? rgb(110, 230, 110) : rgb(240, 100, 90);
    drawStatIcon(i, x, y + 25, c);
    char b[8]; snprintf(b, sizeof(b), "%+d", rewardD[i]);
    textAt(b, x + 7, y + 22, 1, c);
  }
}
void drawPinecone(int x, int y) {
  cv.fillEllipse(x, y, 8, 10, rgb(70, 35, 15));
  cv.fillEllipse(x, y, 7, 9, rgb(140, 95, 50));
  for (int i = -7; i <= 7; i += 3) cv.drawLine(x - 6, y + i, x + 6, y + i - 3, C_CAPD);
  cv.fillRect(x - 1, y - 13, 2, 4, C_CAPD);
}
void drawActor(int actor, uint32_t now, float p, int ox) {
  int W = SCR_W;
  switch (actor) {
    case 1: drawChip(100 + ox, G, (now / 90) % 2 * 2); break;
    case 2: drawChip(96 + ox + (int)(p * 30), G, (now / 90) % 2 * 2);
            drawChip(100 + ox - (int)(p * 60), G - 6 - (int)(p * 40), (now / 80) % 2 * 2);
            if (p > 0.6f) textAt("?", 62 + ox, G - 70, 2, C_RED);
            break;
    case 3: drawOtherSquirrel(104 + ox, G, now, (fur + 1) % 3, 3, (now / 110) % 2 * 3); break;
    case 4: drawBird(W + 15 - (int)(p * (W + 55)), G - 40 - (int)(sinf(p * 3.14f) * 24), (now / 100) % 2, C_JAY, rgb(40, 80, 170)); break;
    case 5: drawDeer(96 + ox, G - 18); break;
    case 6: drawHeron(104 + ox, G - 20); break;
    case 7: { cv.fillEllipse(104 + ox, G - 26, 12, 5, rgb(110, 75, 45));
              int s = (int)(fabsf(sinf(p * 9.4f)) * 10);
              for (int i = 0; i < 5; i++) cv.drawLine(104 + ox, G - 28, 92 + ox + i * 6, G - 32 - s - (i % 2) * 4, C_RIVERL);
              break; }
    case 8: { int hx = (int)(p * (W + 55)) - 30;
              cv.fillEllipse(hx, G + 6, 18, 4, C_TRAILD);
              cv.fillRoundRect(84 + ox, G - 12, 42, 13, 6, C_TRUNK);
              break; }
    case 9: break;                                         // rain is the weather layer
    case 10: drawOwl(104 + ox, imax(22, G - 96), now); break;
    case 11: { int fx = W + 5 - (int)(p * (W + 35)), fy = G / 4 + (int)(p * G / 5);
               cv.fillRoundRect(fx - 9, fy - 4, 18, 8, 3, rgb(150, 110, 80));
               cv.fillTriangle(fx - 9, fy, fx - 16, fy - 2, fx - 16, fy + 3, rgb(150, 110, 80));
               cv.fillCircle(fx + 9, fy - 1, 3, rgb(150, 110, 80));
               break; }
    case 12: drawTree(0, 104 + ox, G - 14, imin(100, G - 20));
             drawHazelnut(104 + ox, G - 60);
             if ((now / 200) % 2) textAt("!!", 80 + ox, imax(2, G - 108), 1, C_RED);
             break;
    case 13: drawBigAcorn(104 + ox, G - 12, C_GOLD); drawGoldShine(104 + ox, G - 12, now); break;
    case 14: cv.fillEllipse(92 + ox, G + 1, 8, 3, C_TRUNKD);
             for (int i = 0; i < 4; i++) cv.fillRect(86 + ox + ((now / 70 + i * 5) % 14), G - 8 - ((now / 50 + i * 7) % 12), 2, 2, C_TRAILD);
             break;
    case 15: { int hx = (int)(p * (W + 120)) - 60; heliNight = true; drawApache(hx, G - 70, 1, now); drawApache(hx - 34, G - 58, 1, now); heliNight = false; break; }
    case 16: heliNight = true; drawChinook((int)(p * (W + 120)) - 60, G - 84, 1, now, true); heliNight = false; break;
    case 17: for (int i = 0; i < 4; i++) drawSoldier(W - 20 - (int)(p * (W + 60)) + i * 12, G + 2, (now / 140 + i) % 2, snapSnow); break;
    case 18: { int kx = (int)(p * (W + 60)) - 30; cv.fillEllipse(kx, G - 30, 14, 3, rgb(230, 120, 40)); cv.fillCircle(kx, G - 36, 3, rgb(220, 170, 130)); break; }
    case 19: drawSign(104 + ox, G); textAt("PINE CAMP", 70 + ox, G - 44, 1, C_DARK); break;
    case 20: drawTurtlesLog(104 + ox, G - 30, p > 0.6f ? 2 : 3, now); break;
    case 21: drawStoneWall(70 + ox, G, 70); break;
    case 22: drawFisherman(110 + ox, G, now); break;
    case 23: { int hx = (int)(p * (W + 120)) - 60; drawBlackHawk(hx, G - 72, 1, now); drawFalcon(hx - 30, G - 64, now); break; }
    case 24: drawBiker((int)(W - p * (W + 60)) + 30, G + 2, -1, rgb(240, 120, 160)); break;
    case 25: drawSnowman(104 + ox, G); break;
    case 26: cv.fillEllipse(104 + ox, G - 3, 18, 5, C_SNOWS); break;
    case 27: for (int i = 0; i < 2; i++) drawSledKid(110 + ox - i * 30 + (int)(p * 20), G - 10 - i * 6); break;
    case 28: cv.fillEllipse(104 + ox, G - 6, 22, 11, C_SNOW); break;
    case 29: cv.fillRect(0, G - 40, W, 40, C_SNOW); cv.fillEllipse(70 + ox + (int)(p * 40), G - 14, 26, 12, rgb(120, 90, 60)); break;
    case 30: if (p > 0.3f && p < 0.7f) drawFishJump(100 + ox, G - 30, (p - 0.3f) / 0.4f); break;
    case 31: drawPicnicTable(108 + ox, G, rgb(150, 60, 45));                       // a family drops a cracker
             drawJogger(124 + ox, G, 0, rgb(80, 140, 200));
             if (p > 0.4f) cv.fillRect(100 + ox - (int)((p - 0.4f) * 40), G - 3, 3, 2, rgb(230, 200, 140)); break;
    case 32: for (int i = 0; i < 2; i++) drawJogger(96 + ox + i * 22 + (int)(sinf(now * 0.006f + i) * 6), G, (now / 160 + i) % 2, i ? C_PINK : rgb(240, 200, 60));
             for (int i = 0; i < 10; i++) cv.drawPixel(80 + ox + (int)(hsh(i, 51) % 60), G - 10 - (int)((now / 40 + i * 7) % 30), rgb(170, 215, 245)); break;
    case 33: drawFence(84 + ox, 140 + ox, G);                                      // a Roosevelt elk behind the fence
             drawDeer(112 + ox, G - 20);
             for (int k = -1; k <= 1; k += 2) { cv.drawLine(118 + ox, G - 40, 118 + ox + k * 6, G - 50, rgb(200, 180, 140)); cv.drawLine(118 + ox + k * 3, G - 45, 118 + ox + k * 8, G - 44, rgb(200, 180, 140)); } break;
    case 34: drawBench(116 + ox, G - 2);                                           // grey whiskers on a bench
             setFur(1); drawSquirrel(1, 110 + ox, G - 9, now, ((now / 1500) % 3) == 0 ? 1 : 0, 0, 0, 0);
             setFur(2); drawSquirrel(1, 128 + ox, G - 9, now, 0, 0, ((now / 400) % 2), 0); setFur(fur); break;
    default: break;
  }
}

void drawAct(uint32_t now) {
  uint32_t tt = since(now, modeStart);
  float p = clampf((float)tt / (float)actDur, 0, 1);
  bool w = isWideScreen();
  setScene(0, w ? SCR_H - 12 : 200, SCR_H);
  int ox = (SCR_W - 135) / 2;
  uint32_t saveSeed = sceneSeed;
  sceneSeed = actSeed;
  useSnapshot();
  int cx = 60 + ox, capY = w ? 6 : 14;
  bool inDen = actPlace < 0;
  if (inDen) {
    drawDen(now, nuts, cozy());
    const char* cap = "Cozy in the den";
    if (actKind == 0) {
      fxEat = p;
      drawPet(cx, G, now, 2, 0, (now / 150) % 2);
      fxEat = 0;
      cap = !snowedIn ? "Supper in the den" : actVar == 5 ? "Snack from the stash!" : "An old seed in the corner...";
    } else if (actKind == 1) {
      drawPet(cx, G, now, 0, 0, (now / 140) % 2);
      for (int i = 0; i < 4; i++) drawTwinkle(cx + 24 + (i % 2) * 10, G - 44 + i * 9, now, i * 3, i % 2 ? TFT_WHITE : C_GOLD);
      cap = !snowedIn ? "Washing up for bed" : actVar == 4 ? "Fluffing the fur" : "Tidying the leaf bed";
    } else if (actKind == 2) {
      drawPet(SCR_W / 2 - 6, SB - 14, now, 1, 0, 0);
      int zs = (now / 500) % 3;
      textAt("Z", SCR_W / 2 + 20 + zs * 6, imax(2, SB - 60 - zs * 10), 1 + (zs > 0), TFT_WHITE);
      cap = snowedIn ? "A long, cozy winter nap" : "Sweet dreams. The lamp is on.";
    } else {                                               // dig failed: tunneling
      cv.fillRect(0, G - 40, SCR_W, 40, C_SNOW);
      drawPet(30 + ox + (int)(p * 60), G, now, 3, 0, ((now / 110) % 2) * 3);
      for (int i = 0; i < 5; i++) cv.fillCircle(10 + ox + (int)(p * 60) + i * 4, G - 30 - ((now / 60 + i * 9) % 20), 2, C_SNOW);
      cap = p < 0.4f ? "Digging, digging..." : "Too much snow!";
    }
    textC(cap, capY, 1, C_CREAM);
  } else if (actKind == 0) {
    if (tint == 2) tint = 1;
    drawPlace(actPlace, 0, now);
    fxEat = p;
    const char* cap = "Yum! An acorn!";
    if (actVar == 0)      { drawRock(98 + ox, G, 12); drawBigAcorn(98 + ox, G - 20 + (int)(p * 3), C_NUT); }
    else if (actVar == 1) { drawBench(96 + ox, G); cap = "Yum! A beechnut!"; }
    else if (actVar == 2) {
      cap = "Maple seeds!";
      for (int i = 0; i < 5 + ox / 24; i++) {
        int sx = 20 + i * 24 + (int)(sinf(now * 0.006f + i) * 8), sy = (int)((tt / 9 + i * 53) % G);
        cv.drawLine(sx, sy, sx + 5, sy - 3, C_LEAF2);
        cv.fillCircle(sx, sy, 2, C_NUT);
      }
    } else if (actVar == 3) {
      cap = "Yum! Berries!";
      cv.fillCircle(100 + ox, G - 12, 14, C_TREE); cv.fillCircle(112 + ox, G - 8, 10, C_TREE2);
      for (int i = 0; i < 5; i++) if (p < 0.2f + i * 0.17f) cv.fillCircle(92 + ox + i * 5, G - 16 + (i % 2) * 8, 2, C_RED);
    } else { drawStump(98 + ox, G); cap = "Pinecone seeds!"; cv.fillEllipse(98 + ox, G - 20, 5, 7, rgb(140, 95, 50)); }
    drawPet(cx, G, now, 2, 0, (now / 150) % 2);
    fxEat = 0;
    for (int i = 0; i < 4; i++) if (p > 0.15f) cv.fillRect(cx + (i - 2) * 9, G - 14 + ((now / 120 + i * 3) % 14), 2, 2, C_NUTL);
    textC(cap, capY, 1, C_DARK);
  } else if (actKind == 1) {
    if (tint == 2) tint = 1;
    drawPlace(actPlace, 0, now);
    const char* cap = "Sweeping up!";
    if (actVar == 0) {
      int lx[4] = {24, 54, 90, 116};
      for (int i = 0; i < 4; i++) if (p < 0.2f + 0.2f * i) drawLeaf(lx[i] + ox, G + 6, (i % 2) ? C_LEAF2 : C_MAPLE2);
      int sx = 30 + ox + (int)(p * 70);
      drawPet(sx, G, now, 0, 0, (now / 150) % 2);
      int bx = sx + 30, sw = ((now / 100) % 2) ? 4 : -4;
      cv.drawLine(bx, G - 26, bx + sw, G - 2, C_TRUNKD);
      cv.fillTriangle(bx + sw - 4, G + 2, bx + sw + 5, G + 2, bx + sw, G - 6, C_LEAF2);
    } else if (actVar == 1) {
      cap = "Splash! Washing up";
      drawPet(cx, G, now, 0, 0, (now / 140) % 2);
      for (int i = 0; i < 6; i++) cv.fillCircle(cx - 26 + (i * 11), G - 30 - ((now / 40 + i * 9) % 22), 2, C_RIVERL);
      if (placeHasRiver(actPlace) && !snapSnow) { cv.fillEllipse(SCR_W - 30, G - 22, 7, 3, rgb(120, 90, 60)); cap = "Washing up, a muskrat splashes by"; }
    } else if (actVar == 2) {
      cap = "Fluffing the tail";
      drawPet(cx, G, now, 0, 0, 0);
      for (int i = 0; i < 4; i++) drawTwinkle(cx + 26 + (i % 2) * 10, G - 44 + i * 9, now, i * 3, i % 2 ? TFT_WHITE : C_GOLD);
    } else {
      cap = "Tidying the nest";
      int r = 16 - (int)(p * 6);
      cv.fillEllipse(100 + ox, G - 4, r + 4, r / 2 + 2, C_LEAF2);
      cv.fillEllipse(100 + ox, G - 7, r, r / 2, C_MAPLE2);
      drawPet(cx, G, now, 0, 0, (now / 150) % 2);
    }
    if (p > 0.75f) { drawTwinkle(30 + ox, G - 50, now, 0, TFT_WHITE); drawTwinkle(112 + ox, G - 70, now, 6, TFT_WHITE); }
    textC(cap, capY, 1, C_DARK);
  } else if (actKind == 2) {
    tint = (actVar == 3) ? 2 : (actVar == 2 ? 0 : 1);
    drawPlace(actPlace, 0, now);
    int px = 67 + ox, py = G;
    int treeH = w ? 118 : 150, nestUp = w ? 58 : 96;
    if (actVar == 0) { drawTree(1, px, G - 10, treeH); cv.fillEllipse(px, G - nestUp, 26, 9, T(C_LEAF2)); py = G - nestUp; }
    else if (actVar == 1) { drawTree(4, px, G - 10, treeH); cv.fillEllipse(px, G - 40, 24, 24, T(C_TRUNKD)); py = G - 22; }
    else if (actVar == 2) { cv.fillRoundRect(26 + ox, G - 14, 84, 16, 8, C_TRUNK); cv.fillEllipse(108 + ox, G - 6, 5, 8, C_NUTL); px = 62 + ox; py = G - 13; }
    else { drawFireflies(now); drawOwl(SCR_W - 30, imax(24, G - 90), now); }
    drawPet(px, py, now, 1, 0, 0);
    int zs = (now / 500) % 3;
    textAt("Z", px + 30 + zs * 6, imax(2, py - 46 - zs * 10), 1 + (zs > 0), TFT_WHITE);
    textAt("z", px + 24, imax(2, py - 36), 1, TFT_WHITE);
    textC(actVar == 3 ? "Hoo-hoo... goodnight!" : "Zzz...", capY, 1, tint == 0 ? C_DARK : TFT_WHITE);
  } else {                                                 // EXPLORE
    // runs (with motion lines) while exploring; once the story happens he only runs if the story is a chase
    int motion = storyMotion(storyIdx);                      // 0 watch/meet 1 dig/find 2 run/chase
    bool running = p < 0.3f || motion == 2;
    float runMs = running ? tt : (float)imin((int)tt, (int)(actDur * 0.3f));
    drawPlace(actPlace, runMs / 14.0f, now);
    int actor = STORIES[storyIdx].actor;
    if (running) for (int i = 0; i < 4; i++) cv.drawFastHLine(4 + ox + ((i * 31 + (int)(now / 6)) % 30), G - 6 - i * 8, 10, TFT_WHITE);
    bool hiding = (actor == 8 && p > 0.4f);
    drawActor(actor, now, p, ox);
    if (!hiding) {
      if (running) drawPet(48 + ox, G, now, 3, 0, ((now / 110) % 2) * 4);
      else if (motion == 1) {                                // digging, then a happy hop with the find
        bool found = p > 0.7f;
        if (!found) for (int i = 0; i < 3; i++) { int f = (int)((now / 90 + i * 3) % 8); cv.fillRect(62 + ox + f * 2, G - 6 - f * 2 + (f * f) / 4, 2, 2, T(C_TRAILD)); }
        cv.fillEllipse(66 + ox, G - 1, 7, 3, T(rgb(70, 45, 25)));               // the little hole
        drawPet(48 + ox, G, now, found ? 4 : 0, 0, found ? ((now / 150) % 2) * 3 : 0);
        if (found && STORIES[storyIdx].cat >= 1 && STORIES[storyIdx].cat != 3) drawSmallAcorn(56 + ox, G - 30, STORIES[storyIdx].cat == 5 ? C_GOLD : C_NUT);
      } else drawPet(48 + ox, G, now, 0, 0, 0);              // watching or meeting someone: standing still
    }
    if (tint == 2) drawFireflies(now);
    if (p < 0.3f) {
      const char* c = actDig ? (actDigOk ? "Dig, dig... out!" : "Digging...") : (stage == 2 ? "Exploring near home" : "Exploring the trail!");
      textC(c, capY, 1, tint == 2 ? TFT_WHITE : C_DARK);
    } else {
      char story[200];
      storyText(storyIdx, story, sizeof(story));
      int endY = 10 + wrapHeight(story, 1, SCR_W - 18);
      cv.fillRoundRect(3, 4, SCR_W - 6, endY - 4 + 6, 6, C_CREAM);
      cv.drawRoundRect(3, 4, SCR_W - 6, endY - 4 + 6, 6, C_WOOD);
      drawWrap(story, SCR_W / 2, 10, 1, C_DARK, SCR_W - 18);
    }
  }
  if (actHeli && !inDen && p > 0.15f && p < 0.85f) {
    float f = (p - 0.15f) / 0.7f;
    int hx = (int)(f * (SCR_W + 120)) - 60;
    heliNight = true;
    if (actHeliKind == 0) drawApache(hx, 16, 1, now); else if (actHeliKind == 1) drawBlackHawk(hx, 16, 1, now); else drawChinook(hx, 20, 1, now, false);
    heliNight = false;
  }
  if (!inDen) drawWeather(now);
  sceneSeed = saveSeed;
  drawReward(tt);
}

// ============================================================ TRAIL-SIGN LOOK (every screen)
void drawSignBg() {
  cv.fillScreen(C_WOODD);
  cv.fillRoundRect(1, 1, SCR_W - 2, SCR_H - 2, 9, C_WOOD);
  cv.fillRoundRect(4, 4, SCR_W - 8, SCR_H - 8, 7, C_MENU);
}
void drawTitleBar(const char* t, uint16_t barCol, int icon) {
  cv.fillRoundRect(4, 4, SCR_W - 8, 20, 7, barCol);
  cv.fillRect(4, 14, SCR_W - 8, 10, barCol);
  int tx = 10;
  if (icon >= 0) {                       // 0 tree 1 acorn 2 splash 3 star 4 sprout 5 helicopter 6 shield 7 game pad
    int ix = 15, iy = 14;
    switch (icon) {
      case 0: cv.fillTriangle(ix - 5, iy + 5, ix, iy - 6, ix + 5, iy + 5, rgb(90, 170, 100)); cv.fillRect(ix - 1, iy + 5, 3, 3, C_TRUNK); break;
      case 1: drawSmallAcorn(ix, iy, C_GOLD); break;
      case 2: for (int i = 0; i < 4; i++) cv.fillCircle(ix - 5 + i * 3, iy + 3 - (i % 2) * 5, 2, C_RIVERL); break;
      case 3: drawSparkle(ix, iy, 5, C_GOLD); break;
      case 4: cv.drawFastVLine(ix, iy - 2, 9, C_LEAF1); cv.fillEllipse(ix - 3, iy - 3, 3, 2, C_LEAF1); cv.fillEllipse(ix + 3, iy - 5, 3, 2, C_LEAF1); break;
      case 5: cv.fillRoundRect(ix - 6, iy - 1, 12, 5, 2, rgb(170, 180, 140)); cv.drawFastHLine(ix - 8, iy - 4, 16, C_CREAM); break;
      case 6: cv.fillCircle(ix, iy, 6, rgb(40, 130, 70)); cv.drawCircle(ix, iy, 6, TFT_WHITE);
              cv.fillRect(ix - 1, iy - 4, 2, 5, TFT_WHITE); cv.fillRect(ix - 1, iy + 3, 2, 2, TFT_WHITE); break;   // trail tip "!"
      default: cv.fillRoundRect(ix - 7, iy - 4, 14, 9, 3, C_CREAM); cv.fillCircle(ix + 3, iy, 1, C_RED); cv.drawFastHLine(ix - 5, iy, 4, C_DARK); break;
    }
    tx = 26;
  }
  int maxc = (SCR_W - tx - 8) / 6;
  char b[40]; strncpy(b, t, sizeof(b) - 1); b[sizeof(b) - 1] = 0;
  if ((int)strlen(b) > maxc) b[imax(0, maxc)] = 0;
  textAt(b, tx, 10, 1, C_CREAM);
}
// tall screen: the left footer hint sits one line up so it never runs into the FRONT/Enter hint
int footLeftY() { return (isWideScreen() || IS_CARDPUTER) ? SCR_H - 16 : SCR_H - 28; }
void drawOkHint(const char* label) {
  int x = SCR_W - 12;
  if ((millis() / 450) % 2) cv.fillTriangle(x, SCR_H - 17, x, SCR_H - 9, x + 5, SCR_H - 13, C_CREAM);
  textR(label, x - 3, SCR_H - 16, 1, C_CREAM);
}

// ============================================================ GAME ICONS (menus, cards)
void drawHeart(int x, int y, uint16_t col) {
  cv.fillCircle(x - 2, y, 2, col); cv.fillCircle(x + 2, y, 2, col);
  cv.fillTriangle(x - 4, y + 1, x + 4, y + 1, x, y + 5, col);
}
void drawGameIcon(int g, int cx, int cy, uint32_t t) {
  switch (g) {
    case G_SHELL: for (int i = -1; i <= 1; i++) cv.fillEllipse(cx + i * 12, cy + 4, 5, 6, rgb(150, 105, 60)); drawSmallAcorn(cx, cy - 8, C_NUT); break;
    case G_MEMORY: cv.fillRoundRect(cx - 12, cy - 9, 11, 16, 2, C_CREAM); cv.fillRoundRect(cx + 1, cy - 9, 11, 16, 2, rgb(40, 110, 60));
                   cv.fillCircle(cx - 6, cy - 1, 3, rgb(60, 60, 60)); cv.fillCircle(cx - 6, cy - 3, 2, TFT_WHITE); break;
    case G_HIDE: drawOwl(cx, cy, t); break;
    case G_COINS: cv.fillCircle(cx - 5, cy, 7, C_GOLD); cv.fillCircle(cx + 6, cy + 2, 7, rgb(220, 180, 60)); cv.drawCircle(cx + 6, cy + 2, 5, C_CAPD); break;
    case G_DICE: case G_RACE: cv.fillRoundRect(cx - 9, cy - 9, 18, 18, 3, C_CREAM);
                 for (int i = 0; i < 3; i++) drawSmallAcorn(cx - 5 + i * 5, cy - 4 + i * 4, C_NUT); break;
    case G_WHACK: cv.fillEllipse(cx, cy + 6, 12, 4, C_DARK); cv.fillRoundRect(cx - 6, cy - 6, 12, 12, 5, rgb(140, 100, 60)); cv.fillCircle(cx, cy - 1, 2, C_DARK); break;
    case G_HERON: drawHeron(cx - 4, cy + 12); break;
    case G_MONTE: cv.fillRoundRect(cx - 9, cy - 8, 18, 12, 4, rgb(120, 120, 125)); cv.fillRect(cx - 7, cy - 4, 14, 4, C_DARK);
                  cv.fillCircle(cx - 3, cy - 2, 1, TFT_WHITE); cv.fillCircle(cx + 3, cy - 2, 1, TFT_WHITE); break;
    case G_CATCH: drawBigAcorn(cx, cy, C_NUT); break;
    case G_LOGHOP: cv.fillRect(cx - 14, cy + 2, 28, 6, C_RIVER); cv.fillRoundRect(cx - 10, cy - 2, 20, 6, 3, C_TRUNK); break;
    case G_SIMON: cv.fillRect(cx - 3, cy - 12, 6, 24, C_TRUNK); drawWoodpecker(cx - 7, cy - 2, t); break;
    case G_FOX: cv.fillTriangle(cx - 9, cy - 4, cx + 9, cy - 4, cx, cy + 8, C_ORANGE); cv.fillTriangle(cx - 9, cy - 4, cx - 6, cy - 11, cx - 3, cy - 4, C_ORANGE);
                cv.fillTriangle(cx + 3, cy - 4, cx + 6, cy - 11, cx + 9, cy - 4, C_ORANGE); cv.fillRect(cx - 2, cy + 4, 4, 3, TFT_WHITE); break;
    case G_SKIP: cv.fillRect(cx - 14, cy + 2, 28, 4, C_RIVER); for (int i = 0; i < 3; i++) cv.drawEllipse(cx - 9 + i * 9, cy + 3, 3, 1, C_RIVERL); cv.fillEllipse(cx + 8, cy - 6, 3, 2, C_ROCK); break;
    case G_TTT: cv.drawFastVLine(cx - 4, cy - 10, 20, C_CREAM); cv.drawFastVLine(cx + 4, cy - 10, 20, C_CREAM);
                cv.drawFastHLine(cx - 10, cy - 4, 20, C_CREAM); cv.drawFastHLine(cx - 10, cy + 4, 20, C_CREAM); drawSmallAcorn(cx - 7, cy - 7, C_NUT); break;
    case G_PEEPER: drawPeeper(cx, cy + 2, (t / 500) % 2); break;
    case G_SNOW: cv.fillCircle(cx - 4, cy + 2, 7, C_SNOW); cv.fillCircle(cx + 7, cy - 4, 4, C_SNOW); break;
    case G_DROP: drawBird(cx, cy, (t / 200) % 2, C_JAY, rgb(40, 80, 170)); break;
    case G_DASH: drawSquirrel(1, cx - 2, cy + 12, t, 3, 0, 0, 0); break;
    case G_SKI: cv.drawLine(cx - 12, cy + 8, cx + 12, cy + 2, C_CREAM); cv.fillTriangle(cx - 4, cy - 8, cx - 8, cy + 4, cx, cy + 4, C_RED); break;
    case G_SLING: drawChinook(cx + 4, cy - 6, 1, t, true); break;
    case G_APACHE: drawApache(cx, cy, 1, t); break;
    case G_TRAIL: drawEbike(cx - 2, cy + 12, 1); drawChestnut(cx + 17, cy - 15); break;
    case G_KART: cv.fillCircle(cx - 8, cy + 6, 3, C_DARK); cv.fillCircle(cx + 8, cy + 6, 3, C_DARK);
                 cv.fillEllipse(cx + 1, cy + 1, 13, 5, C_NUT); cv.fillEllipse(cx - 10, cy, 5, 6, C_CAP); break;
  }
}

// ============================================================ CARDS
// Types: 0 trail news, 1 new game, 2 treasure, 3 ooopsies, 4 growing up, 5 Fort Drum / sky, 6 tip, 7 legendary
void queueCard(const char* title, const char* body, const char* result, int type, int pic) {
  if (cardN >= CARD_Q) return;
  CardMsg& c = cardQ[cardN++];
  fillText(title, c.title, sizeof(c.title));
  fillText(body, c.body, sizeof(c.body));
  fillText(result, c.result, sizeof(c.result));
  c.type = type; c.pic = pic;
  // never interrupt something in progress: the card waits until it's back on the main screen
  bool busy = mode == M_ACT || mode == M_GAME || mode == M_SHAKEEV || mode == M_CALIB || mode == M_HATCH || mode == M_SPLASH ||
              mode == M_TURN || mode == M_ROLL || mode == M_WIPE || mode == M_CONFIRM || mode == M_SECRET || mode == M_LINK;
  if (!busy && mode != M_CARD) { mode = M_CARD; modeStart = nowMs(); cardPage = 0; }
}
void popCard() {
  if (cardN > 0) { memmove(&cardQ[0], &cardQ[1], sizeof(CardMsg) * (CARD_Q - 1)); cardN--; }
  cardPage = 0;
  if (cardN > 0) { mode = M_CARD; modeStart = nowMs(); }
  else if (dead) { mode = M_DEAD; modeStart = nowMs(); }
  else goMain();
}
void toast(const char* s) {
  char buf[64];
  fillText(s, buf, sizeof(buf));
  strncpy(toastText, buf, sizeof(toastText) - 1); toastText[sizeof(toastText) - 1] = 0;
  toastUntil = nowMs() + 3500;
}
uint16_t cardBar(int type) {
  static const uint16_t tK[8] = {K_TRAIL, K_GROW, K_GOLD, K_OOPS, K_GROW, K_SKY, K_TIP, K_LEGEND};
  return tK[clampi(type, 0, 7)];
}
int cardIcon(int type) { static const int tI[8] = {0, 7, 1, 2, 4, 5, 6, 3}; return tI[clampi(type, 0, 7)]; }
void drawStatBarsMini(int x, int y, int w) {
  float v[4] = {hunger, happy, cleanS, energy};
  uint16_t c[4] = {COL_HUNGER, COL_HAPPY, COL_CLEAN, COL_ENERGY};
  for (int i = 0; i < 4; i++) {
    int yy = y + i * 14;
    drawStatIcon(i, x + 5, yy + 4, c[i]);
    cv.drawRect(x + 12, yy, w - 14, 8, C_DIM);
    cv.fillRect(x + 13, yy + 1, (int)(v[i] * (w - 16) / 100), 6, c[i]);
  }
}
void drawCardPic(int pic, int x, int y, int w, int h, uint32_t now) {
  cv.fillRoundRect(x, y, w, h, 5, C_SKY);
  int cx = x + w / 2, gy = y + h - 6;
  cv.fillRect(x + 2, gy, w - 4, 6, C_GRASS);
  if (pic >= 40) { drawTipPic(pic - 40, cx, gy, x, y, w, now); return; }
  switch (pic) {
    case 0: setFur(fur); drawSquirrel(imax(1, stage), cx, gy, now, 4, 0, 0, 1); break;
    case 1: cv.fillRect(cx - 3, gy - 30, 6, 30, C_TRUNK); cv.fillCircle(cx, gy - 36, 16, C_TREE2); cv.fillCircle(cx + 6, gy - 22, 4, C_ORANGE); break;
    case 2: cv.fillRect(x + 2, gy - 14, w - 4, 14, C_RIVER); for (int i = 0; i < 3; i++) cv.drawFastHLine(x + 6 + i * 16, gy - 10 + i * 3, 10, C_RIVERL); break;
    case 3: drawHugeAcorn(cx, gy - 18, C_GOLD); drawGoldShine(cx, gy - 18, now); break;
    case 4: drawApache(cx - 4, y + h / 2 - 6, 1, now); break;
    case 6: cv.fillRect(x + 2, gy - 8, w - 4, 14, C_SNOW); drawSnowman(cx, gy); break;
    case 7: { int k = 0; for (int i = 0; i < NNEST; i++) if ((fam.nestTreasure >> i) & 1) { drawTreasureIcon(i, x + 10 + (k % 4) * 12, y + 12 + (k / 4) * 12); k++; }
              cv.fillEllipse(cx, gy - 2, w / 2 - 6, 6, rgb(150, 95, 45)); break; }
    case 8: cv.fillRect(x, y, w, h, C_MENU); cv.fillRoundRect(cx - 14, y + 10, 28, 24, 5, rgb(120, 180, 240));
            cv.fillTriangle(cx - 14, y + 33, cx + 14, y + 33, cx, y + h - 8, rgb(120, 180, 240)); cv.fillRect(cx - 2, y + 16, 4, 14, TFT_WHITE); break;
    case 9: cv.fillRect(x, y, w, h, C_MENU); drawStatBarsMini(x + 2, y + 6, w - 4); break;
    case 10: drawMeetPic(x, y, w, h, now); break;
    default: if (pic >= 100) { cv.fillRect(x, y, w, h, C_MENUHI); drawGameIcon(pic - 100, cx, y + h / 2, now); } break;
  }
}
// break the body into pages that fit (no tiny text)
int cardPageStarts[6];
int layoutCard(int ci, int size, int maxW, int maxH) {   // (an index, not the struct: Arduino prototypes)
  const CardMsg& c = cardQ[ci];
  int n = 0, len = (int)strlen(c.body), start = 0;
  cardPageStarts[n++] = 0;
  char buf[232];
  while (start < len && n < 6) {
    int bestEnd = len;
    strncpy(buf, c.body + start, sizeof(buf) - 1); buf[sizeof(buf) - 1] = 0;
    if (wrapHeight(buf, size, maxW) <= maxH) break;
    // find the longest prefix (cut at a space) that fits
    bestEnd = start;
    for (int i = start + 1; i <= len; i++) {
      if (c.body[i] != ' ' && c.body[i] != '\n' && c.body[i] != 0) continue;
      int l = i - start; memcpy(buf, c.body + start, l); buf[l] = 0;
      if (wrapHeight(buf, size, maxW) <= maxH) bestEnd = i; else break;
    }
    if (bestEnd <= start) break;
    start = bestEnd + 1;
    cardPageStarts[n++] = start;
  }
  return n;
}
void drawCard(uint32_t now) {
  if (cardN == 0) return;
  const CardMsg& c = cardQ[0];
  drawSignBg();
  drawTitleBar(c.title, cardBar(c.type), cardIcon(c.type));
  bool w = isWideScreen();
  float pop = clampf(since(now, modeStart) / 180.0f, 0, 1);
  if (pop < 1) { int sh = (int)((1 - pop) * 10); cv.fillRect(4, 26, SCR_W - 8, sh, C_MENU); }
  bool hasPic = !(c.type == 6 && false);
  int resultH = c.result[0] ? 14 : 0;
  int textX, textW, textY, textH;
  int px, py, pw, ph;
  if (w) { px = 12; py = 32; pw = 62; ph = SCR_H - 32 - 22 - resultH; textX = 82; textY = 32; textW = SCR_W - textX - 12; textH = ph; }
  else   { px = SCR_W / 2 - 34; py = 32; pw = 68; ph = 56; textX = 12; textY = 96; textW = SCR_W - 24; textH = SCR_H - 96 - 22 - resultH; }
  // big letters when they fit, else small; long text becomes pages
  int size = 1;
  if (longestWordFits(c.body, 2, textW) && wrapHeight(c.body, 2, textW) <= textH) size = 2;
  cardPages = layoutCard(0, size, textW, textH);
  if (cardPage >= cardPages) cardPage = cardPages - 1;
  if (hasPic) drawCardPic(c.pic, px, py, pw, ph, now);
  char buf[232];
  int s0 = cardPageStarts[cardPage], s1 = (cardPage + 1 < cardPages) ? cardPageStarts[cardPage + 1] - 1 : (int)strlen(c.body);
  int l = imax(0, s1 - s0); memcpy(buf, c.body + s0, l); buf[l] = 0;
  drawWrapL(buf, textX, textY, size, C_CREAM, textW);
  if (c.result[0]) {
    int ry = SCR_H - 22 - resultH + 2;
    cv.drawFastHLine(10, ry - 3, SCR_W - 20, C_MENUHI);
    drawSmallAcorn(16, ry + 4, C_NUT);
    textAt(c.result, 26, ry + 1, 1, C_GOLD);
  }
  if (cardPages > 1) { char pg[8]; snprintf(pg, sizeof(pg), "%d/%d", cardPage + 1, cardPages); textAt(pg, 12, footLeftY(), 1, C_DIM); }
  drawOkHint(DEV(cardPage + 1 < cardPages ? "Enter: next" : "Enter: OK", cardPage + 1 < cardPages ? "FRONT: next" : "FRONT: OK"));
}
void updateCard(uint32_t now) {
  if (evTop) { cardN = 0; openMenu(0); return; }
  if (since(now, modeStart) < 600) return;
  if (evAc || evAh || evBc || evBh) {
    PLAY(J_PICK);
    if (cardPage + 1 < cardPages) { cardPage++; modeStart = now - 400; return; }
    popCard();
  }
}

// ============================================================ MAIN SCREEN
void drawBatteryIcon(int x, int y) {
  int b = M5.Power.getBatteryLevel();
  if (b < 0) b = 100;
  if (b > 100) b = 100;
  cv.fillRoundRect(x - 1, y - 1, 18, 10, 2, rgb(20, 30, 25));
  cv.drawRect(x, y, 14, 8, C_DIM);
  cv.fillRect(x + 14, y + 2, 2, 4, C_DIM);
  int w = b * 10 / 100;
  if (w > 0) cv.fillRect(x + 2, y + 2, w, 4, b < 20 ? TFT_RED : TFT_GREEN);
}
uint16_t gaugeCol(int v) { return v > 50 ? rgb(90, 210, 90) : v > 25 ? rgb(240, 200, 40) : rgb(235, 70, 50); }
void drawGauge(int cx, int cy, int r, float val, int which, uint32_t now) {
  int v = (int)(val + 0.5f);
  bool pulse = v <= 25 && ((now / 400) % 2);
  cv.fillCircle(cx, cy, r + 1, rgb(20, 30, 25));
  uint16_t on = pulse ? TFT_WHITE : gaugeCol(v), off = rgb(70, 80, 75);
  for (int a = 0; a < 360; a += 4) {
    float t = (a - 90) * 0.0174533f;
    uint16_t c = (a < v * 360 / 100) ? on : off;
    float cs = cosf(t), sn = sinf(t);
    for (int k = r - 3; k <= r; k++) cv.drawPixel(cx + (int)(cs * k), cy + (int)(sn * k), c);
  }
  uint16_t ic[4] = {C_NUT, rgb(240, 90, 110), rgb(110, 180, 240), rgb(250, 215, 60)};
  drawStatIcon(which, cx, cy, ic[which]);
}
void buildNameLine(char* out, int cap) {
  if (stage == 0) { snprintf(out, cap, "Mystery acorn"); return; }
  const char* words[6];
  int n = 0;
  if (sickNow) words[n++] = "sick";
  if (isHyper()) words[n++] = "hyper";
  if (hunger < 25) words[n++] = "hungry";
  if (energy < 25) words[n++] = "sleepy";
  if (cleanS < 25 && n < 6) words[n++] = "messy";
  if (happy < 25 && n < 6) words[n++] = "bored";
  if (n == 0) { snprintf(out, cap, "%s is %s", petName(), funzzy() ? "having funzzies" : "happy"); return; }
  int len = snprintf(out, cap, "%s is ", petName());
  for (int i = 0; i < n && len < cap - 1; i++) {
    const char* sep = (i == 0) ? "" : (i == n - 1) ? " and " : ", ";
    len += snprintf(out + len, cap - len, "%s%s", sep, words[i]);
  }
}
void drawHeader(uint32_t now) {
  // four circle gauges, top-left
  float v[4] = {hunger, happy, cleanS, energy};
  for (int i = 0; i < 4; i++) drawGauge(13 + i * 25, 14, 10, v[i], i, now);
  // name line, nuts, battery
  int lx = 112, areaW = SCR_W - lx - 26;
  char line[80];
  buildNameLine(line, sizeof(line));
  bool tall = !isWideScreen();
  if (tall) { lx = 4; areaW = SCR_W - 8; }
  int ly = tall ? 30 : 6;
  cv.fillRoundRect(lx - 2, ly - 2, areaW + 4, 12, 3, rgb(20, 30, 25));
  int tw = (int)strlen(line) * 6;
  cv.setClipRect(lx, ly - 1, areaW, 10);
  uint16_t col = (sickNow || hunger < 25 || energy < 25 || cleanS < 25 || happy < 25) ? C_GOLD : C_CREAM;
  if (tw <= areaW) textAt(line, lx, ly, 1, col);
  else { int span = tw + 30, off = (int)((now / 45) % span); textAt(line, lx - off, ly, 1, col); textAt(line, lx - off + span, ly, 1, col); }
  cv.clearClipRect();
  drawBatteryIcon(SCR_W - 20, 4);
  char nb[10]; snprintf(nb, sizeof(nb), "%d", nuts);
  int ny = tall ? 44 : 20;
  cv.fillRoundRect(SCR_W - 10 - (int)strlen(nb) * 6 - 12, ny - 2, (int)strlen(nb) * 6 + 16, 12, 3, rgb(20, 30, 25));
  drawSmallAcorn(SCR_W - 10 - (int)strlen(nb) * 6 - 5, ny + 3, C_NUT);
  textR(nb, SCR_W - 6, ny, 1, C_NUTL);
  for (int i = 0; i < 3; i++) drawHeart(SCR_W - 60 + i * 9 - (tall ? 40 : 0), ny + 3, i < hearts() ? C_RED : rgb(70, 70, 70));
}
void drawHintStrip() {
  int y = SCR_H - 11;
  cv.fillRect(0, y, SCR_W, 11, rgb(20, 30, 25));
  const char* h;
  int ph = (nowMs() / 3000) % 3;                        // StickS3: the printed button names, FRONT and SIDE
  if (IS_CARDPUTER) h = snowedIn ? "F feed  E dig out  C clean  R rest" : "F feed  E explore  C clean  R rest";
  else if (isWideScreen()) h = (ph != 1) ? "FRONT: feed     SIDE: clean"
                                         : (snowedIn ? "Hold FRONT: dig out  SIDE: rest" : "Hold FRONT: explore  SIDE: rest");
  else h = ph == 0 ? "FRONT feed SIDE clean" : ph == 1 ? (snowedIn ? "Hold FRONT: dig out" : "Hold FRONT: explore") : "Hold SIDE: rest";
  textC(h, y + 2, 1, C_DIM);
}
void drawToast(uint32_t now) {
  if (now >= toastUntil || !toastText[0]) return;
  int lines = ((int)strlen(toastText) > (SCR_W - 18) / 6) ? 2 : 1;
  int h = lines * 11 + 8, y = isWideScreen() ? 32 : 58;
  cv.fillRoundRect(4, y, SCR_W - 8, h, 5, C_WOOD);
  cv.fillRoundRect(6, y + 2, SCR_W - 12, h - 4, 4, C_CREAM);
  drawWrap(toastText, SCR_W / 2, y + 5, 1, C_DARK, SCR_W - 18);
}
void drawHatchHint() {                    // at the top, so the acorn on the ground stays in view
  bool w = isWideScreen();
  const char* l1 = (hatchTaps == 0) ? (w ? "Something is inside..." : "Something inside!") : (hatchTaps == 1) ? "It's moving!" : "Almost there!";
  const char* l2 = IS_CARDPUTER ? "Press Enter, or shake, to help it hatch" : "Tap FRONT or SIDE, or shake, to help it hatch";
  int y = 4, h = w ? 34 : 52;
  cv.fillRoundRect(6, y, SCR_W - 12, h, 6, C_WOOD);
  cv.fillRoundRect(8, y + 2, SCR_W - 16, h - 4, 5, C_MENU);
  int cx0 = w ? 20 : SCR_W / 2 - 14;
  for (int i = 0; i < HATCH_TAPS; i++) { int px = cx0 + i * 14; cv.drawCircle(px, y + 9, 5, C_CREAM); if (i < hatchTaps) cv.fillCircle(px, y + 9, 3, C_ORANGE); }
  if (w) { textAt(l1, 64, y + 5, 1, TFT_YELLOW); drawWrap(l2, SCR_W / 2, y + 18, 1, C_CREAM, SCR_W - 20); }
  else { textC(l1, y + 17, 1, TFT_YELLOW); drawWrap(l2, SCR_W / 2, y + 28, 1, C_CREAM, SCR_W - 20); }
}
void drawShakeEvent(uint32_t now);
void drawMain(uint32_t now) {
  bool showBars = !(barsHidden && stage >= 1);
  useLiveScene();
  cv.fillScreen(TFT_BLACK);
  if (isWideScreen()) setScene(0, SCR_H - 10, SCR_H);
  else setScene(0, SCR_H - 22, SCR_H);
  if (stage == 0) tint = 0;
  bool den = inDen();
  if (den) { setScene(0, SCR_H - 8, SCR_H); drawDen(now, nuts, cozy()); }
  else { drawPlace(place, sceneScroll, now); drawSkyEvent(now); drawTrailEvent(now); }
  if (tint == 2 && !den) drawFireflies(now);
  if (mode == M_SHAKEEV) drawShakeEvent(now);
  else if (stage == 0) {
    // 12/14 (his idea): when Squirrel Hunter XP rides by, the acorn wiggles to get noticed. He keeps riding.
    // Just for fun: it's not a hatch tap and makes no sound.
    bool look = (evKind == 8 || evKind == 10) && abs(trailEvX(now) - (SCW / 2 - 7)) < 55;
    int amp = (now - tapTime < 450) ? 3 : look ? 2 : 0;
    drawAcorn(SCW / 2 - 7, G, now, imin(hatchTaps, 2), amp);
    if (look && amp == 2 && (now / 250) % 3) drawBubble(SCW / 2 - 7, G - 50, "!!");
  }
  else {
    drawMainPet(now); if (!den) reactToEvents(now);
    if (visitUntil && (int32_t)(visitUntil - now) > 0) drawOtherSquirrel((int)sqX > SCW / 2 ? (int)sqX - 40 : (int)sqX + 40, G, now, visitFur, (now / 600) % 2 ? 0 : 4, 1);   // a friend from MEET-UP visits
  }
  if (!den) drawWeather(now);
  if (now < speechUntil && stage >= 1) drawBubble((int)sqX, petTop() - 6, speech);
  if (stage == 0) { drawHatchHint(); drawToast(now); return; }
  if (showBars) { drawHeader(now); drawHintStrip(); }
  drawToast(now);
}

// ============================================================ THE GOODBYE
bool waitedForYou = false;
void drawDead(uint32_t now) {
  bool w = isWideScreen();
  useLiveScene();
  tint = 2; weather = 0;
  cv.fillScreen(TFT_BLACK);
  uint32_t tt = since(now, modeStart);
  if (w) { setScene(0, SCR_H - 16, SCR_H); SCW = 120; }
  else setScene(0, 150, 170);
  if (snowedIn) drawDen(now, 0, cozy()); else drawPlace(place, 0, now);
  drawFireflies(now);
  int ax = SCW / 2, glow = tt > 4000;
  if (glow) for (int i = 0; i < 4; i++) drawTwinkle(ax + (int)(cosf(i * 1.57f + now * 0.002f) * 18), G - 18 + (int)(sinf(i * 1.57f + now * 0.002f) * 14), now, i * 3, C_GLOW);
  drawAcorn(ax, G, now, 0, glow ? 2 : 0);
  char buf[60], why[60], age[32];
  const char* she = isGirl ? "She" : "He";
  if (dead == 1)      snprintf(why, sizeof(why), "%s was too hungry.", she);
  else if (dead == 2) snprintf(why, sizeof(why), "%s was too sad.", she);
  else if (dead == 4) snprintf(why, sizeof(why), "%s got too sick.", she);
  else                snprintf(why, sizeof(why), "%s lived a long, happy life.", she);
  snprintf(buf, sizeof(buf), "%s has passed away", petName());
  snprintf(age, sizeof(age), "Age: %d trail days", ageDays());
  int px = w ? 122 : 6, pw = w ? SCR_W - 126 : SCR_W - 12, py = w ? 6 : 174, ph = w ? SCR_H - 12 : SCR_H - 180;
  cv.fillRoundRect(px, py, pw, ph, 6, C_WOOD);
  cv.fillRoundRect(px + 2, py + 2, pw - 4, ph - 4, 5, C_MENU);
  int cx = px + pw / 2, mw = pw - 10;
  int y = py + 6;
  if (!glow) {
    if (waitedForYou) { y = drawWrap("$ waited for you. Every squirrel's story deserves a goodbye.", cx, y, 1, C_GOLD, mw); y += 3; }
    y = drawWrap(buf, cx, y, 1, C_CREAM, mw);
    y = drawWrap(why, cx, y + 3, 1, C_DIM, mw);
    drawWrap(age, cx, y + 3, 1, C_NUTL, mw);
  } else {
    char s[80]; snprintf(s, sizeof(s), "%s saved one last acorn... for you.", petName());
    y = drawWrap(s, cx, y, 1, C_GOLD, mw);
    drawWrap(DEV("Enter: keep it", "FRONT: keep it"), cx, y + 6, 1, TFT_GREEN, mw);
    drawWrap(DEV("Esc: menu", "FRONT+SIDE: menu"), cx, py + ph - 14, 1, C_DIM, mw);
  }
}
void startLegacy();
void updateDead(uint32_t now) {
  if (evChord || evTop) { openMenu(0); return; }
  if (since(now, modeStart) > 4000 && (evAc || evAh)) { PLAY(J_PICK); startLegacy(); }
}
void startLegacy() {                     // the saved acorn becomes the next generation
  stopMusic();
  int inherit = imin(nuts, 3 + (int)rnd(3));
  if (nuts < 3) inherit = nuts;
  int pf = fur, fav = favoriteGame();
  fam.generation++;
  if (fam.generation >= 10) fam.badges |= 2;
  waitedForYou = false;
  newAcorn(true, inherit, pf, fav);
  if (fam.generation == 5 && !fam.rolledGen5) { fam.rolledGen5 = 1; saveGame(); mode = M_ROLL; modeStart = nowMs(); startMusic(1); return; }
  goMain();
  char b[160];
  snprintf(b, sizeof(b), "The acorn is warm... something is inside! Generation %d of the Nutty family.", fam.generation);
  queueCard("A new acorn", b, inherit > 0 ? "Inherited nuts from the stash" : "", 4, 3);
}

// ============================================================ GROWING UP, SICK, NEW DAY
void showGrowCards() {
  char b[200];
  snprintf(b, sizeof(b), "%s is now %s %s!\nAge: %d trail days.", petName(), stage == 3 ? "an" : "a", stageName(), ageDays());
  PLAY(J_GROW);
  queueCard("Growing up!", b, "", 4, 0);
  const char* news = (stage == 2) ? "New: Explore near home (until the lamp comes on). More games to learn."
                                  : "New: Explore anywhere, any time. Grown-up games to learn.";
  queueCard("What's new", news, "", 4, 9);
  int k = 1 + (int)(dr(13, stage) % 2);
  for (int i = 0; i < k; i++) tryLearn(i == 0 ? "To celebrate," : "Then");
  checkCousin();
  saveGame();
}
void onNewDay() {
  int d = worldDay();
  if (dayDone == d) return;
  bool first = dayDone < 0;
  dayDone = d;
  if (first) return;                      // booting up: no announcements
  capCheck();
  nestFindToday = 0;
  if (d % SEASON_DAYS == 0) {
    static const char* const tSN[4] = {"Spring", "Summer", "Fall", "Winter"};
    static const char* const tST[4] = {"Flowers, rain and baby birds on the Black River Trail!", "Warm days and fireflies at night!",
                                      "The maples are turning red and gold. Extra acorns!", "Snow is falling on Watertown..."};
    char t[24]; snprintf(t, sizeof(t), "%s is here!", tSN[lSeason]);
    jAdd(J_SEASON);
    queueCard(t, tST[lSeason], "", lSeason == 3 ? 5 : 0, lSeason == 3 ? 6 : 1);
    if (lSeason == 3) { jAdd(J_WINTER); explainOnce(EX_SNOWED); }
  }
  if (meltDay) { jAdd(J_MELT); queueCard("Melt day!", "The sun melted a way out. $ can go out and play in the snow!", "", 0, 6); }
  else if (crowd == 3) { jAdd(J_HOLIDAY); queueCard("Holiday!", "It's a holiday on the trail! Lots of visitors today.", "", 0, 1); }
  if ((lWeather == 1 || lWeather == 3) && stage >= 1) explainOnce(EX_VR);
  if (stage == 3 && !pet.oldWarned && ageDays() >= oldAgeDay() - 1) {
    pet.oldWarned = 1;
    queueCard("Getting very old", "$ is getting very old. Spend some time together.", "", 4, 0);
  }
  checkCousin();
  saveGame();
}

// ============================================================ MENUS (one item per screen)
// menuId: 0 top, 1 games, 2 settings, 3 power
const int MI_GAMES = 0, MI_STATUS = 1, MI_JOURNAL = 2, MI_WARD = 3, MI_SETTINGS = 4, MI_POWER = 5, MI_NEW = 6, MI_ABOUT = 7, MI_MEET = 8, MI_BACK = 9, MI_LINK = 10;   // #52: LINK GAMES sits in MENU right under MEET-UP
const int MI_LINK_POS = 9;               // its place in the MENU list (BACK is after it)
// settings ids
const int SI_VOL = 0, SI_BRI = 1, SI_LEVEL = 2, SI_ALERTS = 3, SI_SCREEN = 4, SI_TILT = 5, SI_TURN = 6, SI_FLIP = 7, SI_SPEED = 8, SI_BACK = 9, SI_MUSIC = 10;
int menuIds[NG + 4];
int menuCount() {
  int n = 0;
  if (menuId == 0) { for (int i = 0; i <= MI_MEET; i++) menuIds[n++] = i; menuIds[n++] = MI_LINK; menuIds[n++] = MI_BACK; }
  else if (menuId == 1) { for (int g = 0; g < NG; g++) if (knows(g)) menuIds[n++] = g; menuIds[n++] = -1; }   // #52: GAMES = your own games only
  else if (menuId == 4) { for (int i = 0; i < LK_N; i++) menuIds[n++] = 100 + i; menuIds[n++] = -1; }
  else if (menuId == 2) {
    menuIds[n++] = SI_VOL; menuIds[n++] = SI_MUSIC; menuIds[n++] = SI_BRI; menuIds[n++] = SI_LEVEL; menuIds[n++] = SI_ALERTS;
    if (!IS_CARDPUTER) menuIds[n++] = SI_SCREEN;
    menuIds[n++] = SI_TILT;
    if (!IS_CARDPUTER && screenMode == 0) menuIds[n++] = SI_TURN;
    if (IS_CARDPUTER) menuIds[n++] = SI_FLIP;
    menuIds[n++] = SI_SPEED; menuIds[n++] = SI_BACK;
  } else { menuIds[n++] = 0; menuIds[n++] = 1; menuIds[n++] = 2; }
  return n;
}
void openMenu(int id) {
  menuId = id; menuSel = 0; menuSlideT = 0;
  mode = M_MENU; modeStart = nowMs();
  if (gPaused) gPaused = false;
}
void closeMenus() {
  saveGame(); saveSettings();
  if (dead) { mode = M_DEAD; modeStart = nowMs(); }
  else goMain();
}
const char* gameBlocked(int g) {          // learned, but can't play right now
  if (TEST_ALL_GAMES) return nullptr;
  if (g == G_SNOW && !(lSeason == 3)) return "Waiting for snow!";
  if (g == G_DASH && isElder()) return "Too old to dash!";
  if (g == G_KART && (lSeason == 3 || snowGround)) return "Snow on the hill! Try Ski Slalom.";
  return nullptr;
}
void itemText(int id, const char** l1, const char** l2, char* desc, int cap) {
  static char v1[24];
  *l2 = nullptr;
  if (menuId == 0) {
    static const char* const tL[11] = {"GAMES", "STATUS", "JOURNAL", "WARDROBE", "SETTINGS", "POWER", "NEW GAME", "ABOUT", "MEET-UP", "BACK", "LINK"};
    *l1 = tL[id];
    if (id == MI_LINK) *l2 = "GAMES";
    if (id == MI_MEET && bleOn) *l2 = "is ON";
    switch (id) {
      case 0: snprintf(desc, cap, "Play a game"); break;
      case 1: snprintf(desc, cap, "How %s is doing", stage ? petName() : "the acorn"); break;
      case 2: snprintf(desc, cap, "Everything you've found"); break;
      case 3: snprintf(desc, cap, "Hats and outfits"); break;
      case 4: snprintf(desc, cap, "Sound, screen, and more"); break;
      case 5: snprintf(desc, cap, "Turn off or restart"); break;
      case 6: snprintf(desc, cap, "Start over from an acorn"); break;
      case 7: snprintf(desc, cap, "Who made this game"); break;
      case MI_LINK: snprintf(desc, cap, "%s", friendNear() ? "Play a game with a friend" : bleOn ? "Waiting for a friend nearby..." : "Turn on MEET-UP first"); break;
      case 8: if (bleOn) snprintf(desc, cap, "%lu:%02lu left. Pick to turn off", (unsigned long)(meetLeftS() / 60), (unsigned long)(meetLeftS() % 60));
              else snprintf(desc, cap, "Look for friends nearby (5 min)"); break;
      default: snprintf(desc, cap, "Return to %s", stage ? petName() : "the acorn"); break;
    }
  } else if (menuId == 1) {
    if (id < 0) { *l1 = "BACK"; snprintf(desc, cap, "More games are hiding on the trail..."); return; }
    *l1 = GAMES[id].line1; *l2 = GAMES[id].line2;
    const char* b = gameBlocked(id);
    int best = fam.best[id][difficulty];
    if (b) snprintf(desc, cap, "%s", b);
    else if (best > 0) snprintf(desc, cap, "%s  Best: %d", GAMES[id].desc, best);
    else snprintf(desc, cap, "%s", GAMES[id].desc);
  } else if (menuId == 4) {
    if (id < 0) { *l1 = "BACK"; snprintf(desc, cap, "Back to MENU"); return; }
    *l1 = LK_NAME[id - 100]; snprintf(desc, cap, "%s", LK_DESC[id - 100]);
  } else if (menuId == 2) {
    static const char* const tDIFF[3] = {"Easy", "Normal", "Hard"};
    static const char* const tSCR[4] = {"Auto", "Wide", "Wide flipped", "Tall"};
    switch (id) {
      case SI_VOL: *l1 = "VOLUME"; if (volume) snprintf(v1, sizeof(v1), "%d", volume); else snprintf(v1, sizeof(v1), "Off"); *l2 = v1; snprintf(desc, cap, "Sounds and music"); break;
      case SI_BRI: *l1 = "BRIGHTNESS"; snprintf(v1, sizeof(v1), "%d of 4", briIdx); *l2 = v1; snprintf(desc, cap, "How bright the screen is"); break;
      case SI_LEVEL: *l1 = "LEVEL"; *l2 = tDIFF[difficulty]; snprintf(desc, cap, "Makes games easier or harder"); break;
      case SI_MUSIC: *l1 = "MUSIC"; *l2 = musicSetting ? "On" : "Off"; snprintf(desc, cap, "Title screen and goodbye songs"); break;
      case SI_ALERTS: *l1 = "ALERTS"; *l2 = sleepAlerts ? "On" : "Off"; snprintf(desc, cap, "Beeps when a circle runs low"); break;
      case SI_SCREEN: *l1 = "SCREEN"; *l2 = tSCR[screenMode]; snprintf(desc, cap, screenMode ? "Stays this way" : "Turns the way you hold it"); break;
      case SI_TILT: *l1 = "TILT SETUP"; snprintf(desc, cap, "Tilt to steer in games"); break;
      case SI_TURN: *l1 = "TURN SETUP"; snprintf(desc, cap, "Turn it on its side and the screen follows"); break;
      case SI_FLIP: *l1 = "FLIP SCREEN"; *l2 = cpFlip ? "Flipped" : "Normal"; snprintf(desc, cap, "Hold it upside down"); break;
      case SI_SPEED: *l1 = "GAME SPEED"; *l2 = fam.speed ? "Normal" : "Fast"; snprintf(desc, cap, "Picked at New Game"); break;
      default: *l1 = "BACK"; snprintf(desc, cap, "Back to the menu"); break;
    }
  } else {
    static const char* const tL[3] = {"TURN OFF", "RESTART", "BACK"};
    *l1 = tL[id];
    snprintf(desc, cap, id == 0 ? "%s naps until you're back" : id == 1 ? "Restart the device" : "Back to the menu", petName());
  }
}
void drawMenuIcon(int id, int cx, int cy, uint32_t t) {
  if (menuId == 4) { if (id >= 100) drawGameIcon(LK_ICON[id - 100], cx, cy, t); else cv.fillTriangle(cx - 10, cy, cx + 4, cy - 9, cx + 4, cy + 9, C_CREAM); return; }
  if (menuId == 1) { if (id >= 0) drawGameIcon(id, cx, cy, t); else cv.fillTriangle(cx - 10, cy, cx + 4, cy - 9, cx + 4, cy + 9, C_CREAM); return; }
  if (menuId == 2) {
    if (id == SI_BACK) { cv.fillTriangle(cx - 10, cy, cx + 4, cy - 9, cx + 4, cy + 9, C_CREAM); return; }
    if (id == SI_VOL) { cv.fillRect(cx - 10, cy - 4, 6, 8, C_CREAM); cv.fillTriangle(cx - 4, cy - 4, cx + 3, cy - 10, cx + 3, cy + 10, C_CREAM);
                        for (int i = 0; i < volume; i++) cv.drawFastVLine(cx + 7 + i * 3, cy - i * 2, i * 4 + 1, C_GOLD); return; }
    if (id == SI_BRI) { cv.fillCircle(cx, cy, 6, C_GOLD); for (int i = 0; i < 8; i++) cv.drawLine(cx + (int)(cosf(i * 0.785f) * 9), cy + (int)(sinf(i * 0.785f) * 9), cx + (int)(cosf(i * 0.785f) * 12), cy + (int)(sinf(i * 0.785f) * 12), C_GOLD); return; }
    if (id == SI_TILT) { cv.drawCircle(cx, cy, 10, C_CREAM); cv.drawCircle(cx, cy, 9, C_CREAM); cv.drawLine(cx - 9, cy, cx + 9, cy, C_CREAM); cv.fillCircle(cx, cy, 3, C_CREAM); return; }
    if (id == SI_TURN || id == SI_SCREEN || id == SI_FLIP) { cv.drawRoundRect(cx - 10, cy - 6, 20, 12, 2, C_CREAM); cv.drawRoundRect(cx - 5, cy - 11, 10, 20, 2, C_DIM); return; }
    if (id == SI_MUSIC) { cv.fillCircle(cx - 5, cy + 6, 4, C_CREAM); cv.fillCircle(cx + 7, cy + 3, 4, C_CREAM); cv.fillRect(cx - 2, cy - 9, 2, 15, C_CREAM); cv.fillRect(cx + 10, cy - 12, 2, 15, C_CREAM);
                          cv.fillRect(cx - 2, cy - 12, 14, 3, C_CREAM); if (!musicSetting) cv.drawLine(cx - 11, cy - 11, cx + 13, cy + 11, C_RED); return; }
    if (id == SI_SPEED) { cv.drawCircle(cx, cy, 10, C_CREAM); cv.drawLine(cx, cy, cx + 6, cy - 5, C_GOLD); return; }
    drawSparkle(cx, cy, 8, C_GOLD); return;
  }
  if (menuId == 3) { if (id == 0) { cv.fillCircle(cx, cy, 9, C_GLOW); cv.fillCircle(cx + 4, cy - 3, 8, C_MENU); }
                     else if (id == 1) { cv.drawCircle(cx, cy, 9, C_CREAM); cv.fillTriangle(cx + 7, cy - 9, cx + 12, cy - 3, cx + 4, cy - 3, C_CREAM); }
                     else cv.fillTriangle(cx - 10, cy, cx + 4, cy - 9, cx + 4, cy + 9, C_CREAM); return; }
  switch (id) {
    case MI_GAMES: drawGameIcon(G_SHELL, cx, cy, t); break;
    case MI_STATUS: drawHeart(cx - 6, cy - 2, C_RED); for (int i = 0; i < 3; i++) cv.fillRect(cx + 2, cy - 6 + i * 5, 4 + i * 3, 3, i == 0 ? COL_HAPPY : i == 1 ? COL_CLEAN : COL_ENERGY); break;
    case MI_JOURNAL: cv.fillRoundRect(cx - 9, cy - 11, 18, 22, 2, rgb(150, 100, 60)); cv.fillRect(cx - 7, cy - 9, 14, 18, C_CREAM); drawSmallAcorn(cx, cy, C_NUT); break;
    case MI_WARD: cv.fillRoundRect(cx - 10, cy - 4, 20, 8, 3, rgb(240, 140, 40)); cv.fillTriangle(cx - 8, cy - 3, cx - 5, cy - 11, cx - 2, cy - 3, rgb(240, 140, 40));
                  cv.fillTriangle(cx + 2, cy - 3, cx + 5, cy - 11, cx + 8, cy - 3, rgb(240, 140, 40)); break;
    case MI_SETTINGS: cv.fillCircle(cx, cy, 8, C_CREAM); for (int i = 0; i < 8; i++) cv.fillCircle(cx + (int)(cosf(i * 0.785f) * 9), cy + (int)(sinf(i * 0.785f) * 9), 3, C_CREAM); cv.fillCircle(cx, cy, 3, C_MENU); break;
    case MI_POWER: cv.fillCircle(cx, cy, 9, C_GLOW); cv.fillCircle(cx + 4, cy - 3, 8, C_MENU); break;
    case MI_NEW: drawNutBody(cx, cy + 14); drawCracks(cx, cy + 14, 2); break;
    case MI_ABOUT: cv.fillRoundRect(cx - 11, cy - 7, 22, 15, 4, C_RED); cv.fillTriangle(cx - 3, cy - 4, cx - 3, cy + 4, cx + 5, cy, TFT_WHITE); break;
    case MI_MEET: drawHeart(cx - 4, cy - 2, C_RED); for (int k = 0; k < 3; k++) { cv.drawCircle(cx, cy, 8 + k * 4, rgb(80, 150, 230)); } break;
    case MI_LINK: for (int k = 0; k < 2; k++) cv.drawCircle(cx, cy, 10 + k * 4, rgb(80, 150, 230)); drawGameIcon(G_TTT, cx, cy, t); break;
    default: cv.fillTriangle(cx - 10, cy, cx + 4, cy - 9, cx + 4, cy + 9, C_CREAM); break;
  }
}
// small Squirrel Hunter XP riding along the bottom of the menu
void drawMiniRider(int x, int g, int dir, uint32_t t) {
  uint16_t fr = rgb(25, 25, 25);
  cv.drawCircle(MX(x, -7, dir), g - 4, 4, fr); cv.drawCircle(MX(x, 8, dir), g - 4, 4, fr);
  cv.drawLine(MX(x, -7, dir), g - 4, MX(x, 0, dir), g - 5, fr); cv.drawLine(MX(x, 0, dir), g - 5, MX(x, 8, dir), g - 4, fr);
  cv.drawLine(MX(x, -2, dir), g - 11, MX(x, 6, dir), g - 11, fr); cv.drawLine(MX(x, 6, dir), g - 11, MX(x, 8, dir), g - 4, fr);
  hRect(x, -12, g - 13, 5, 5, dir, rgb(20, 20, 22));                     // backpack
  cv.drawFastVLine(MX(x, 8, dir), g - 24, 12, fr);                       // camera stick
  cv.fillRect(MX(x, 8, dir) - 1, g - 26, 3, 3, fr);
  cv.fillRect(MX(x, 9, dir), g - 15, 3, 3, rgb(140, 140, 145));           // Chestnut
  hRect(x, -1, g - 19, 6, 8, dir, SH_SHIRT);                             // rider
  cv.fillRect(MX(x, 1, dir) - 2, g - 24, 5, 5, SH_SKIN);
  cv.fillRect(MX(x, 1, dir) - 3, g - 22, 7, 1, SH_SHADE);
  cv.fillRoundRect(MX(x, 1, dir) - 3, g - 27, 7, 4, 2, SH_HAT);           // squirrel hat
  cv.fillRect(MX(x, -1, dir), g - 11, 4, 5, SH_PANT);
}
void drawRiderStrip(uint32_t now, int y0, int h) {
  cv.fillRect(4, y0, SCR_W - 8, h, rgb(40, 70, 50));
  cv.fillRect(4, y0 + h - 7, SCR_W - 8, 4, C_PAVE);
  int span = SCR_W + 60, per = 9000;
  uint32_t k = now % (per * 2);
  int dir = k < (uint32_t)per ? 1 : -1;
  float p = (k % per) / (float)per;
  int x = dir > 0 ? (int)(p * span) - 30 : SCR_W + 30 - (int)(p * span);
  cv.setClipRect(4, y0, SCR_W - 8, h);
  drawMiniRider(x, y0 + h - 4, dir, now);
  cv.clearClipRect();
}
void drawMenuItem(int id, int ox, uint32_t now) {
  const char *l1, *l2;
  char desc[64];
  itemText(id, &l1, &l2, desc, sizeof(desc));
  bool w = isWideScreen();
  bool blocked = (menuId == 1 && id >= 0 && gameBlocked(id));
  uint16_t nameCol = blocked ? C_DIM : C_CREAM;
  if (w) {
    int ix = 40 + ox, iy = 58;
    cv.fillRoundRect(ix - 26, iy - 24, 52, 48, 8, C_MENUHI);
    drawMenuIcon(id, ix, iy, now);
    int tx = 74 + ox, tw = SCR_W - 74 - 10;
    char nm[40];
    if (l2 && menuId != 2) snprintf(nm, sizeof(nm), "%s %s", l1, l2); else snprintf(nm, sizeof(nm), "%s", l1);
    int size = (longestWordFits(nm, 2, tw) && wrapHeight(nm, 2, tw) <= 56) ? 2 : 1;
    int y = drawWrapL(nm, tx, 32, size, nameCol, tw);
    if (menuId == 2 && l2) {                 // the value in a box
      int bw = (int)strlen(l2) * 6 + 14;
      cv.fillRoundRect(tx, y + 2, bw, 15, 4, C_WOOD);
      textAt(l2, tx + 7, y + 6, 1, C_GOLD);
      y += 20;
    }
    drawWrapL(desc, tx, y + 2, 1, C_DIM, tw);
  } else {
    int cx = SCR_W / 2 + ox, iy = 54;
    cv.fillRoundRect(cx - 26, iy - 24, 52, 48, 8, C_MENUHI);
    drawMenuIcon(id, cx, iy, now);
    char nm[40];
    if (l2 && menuId != 2) snprintf(nm, sizeof(nm), "%s %s", l1, l2); else snprintf(nm, sizeof(nm), "%s", l1);
    int size = longestWordFits(nm, 2, SCR_W - 16) ? 2 : 1;
    int y = drawWrap(nm, cx, 86, size, nameCol, SCR_W - 16);
    if (menuId == 2 && l2) {
      int bw = (int)strlen(l2) * 6 + 14;
      cv.fillRoundRect(cx - bw / 2, y + 2, bw, 15, 4, C_WOOD);
      textCX(l2, cx, y + 6, 1, C_GOLD);
      y += 20;
    }
    drawWrap(desc, cx, y + 4, 1, C_DIM, SCR_W - 16);
  }
}
void drawMenu(uint32_t now) {
  drawSignBg();
  int n = menuCount();
  if (menuSel >= n) menuSel = n - 1;
  static const char* const tT[5] = {"MENU", "GAMES", "SETTINGS", "POWER", "LINK GAMES"};
  drawTitleBar(tT[menuId], C_SIGNBAR, menuId == 1 ? 7 : -1);
  char cnt[10]; snprintf(cnt, sizeof(cnt), "%d / %d", menuSel + 1, n);
  textR(cnt, SCR_W - 10, 10, 1, C_DIM);
  bool w = isWideScreen();
  int stripH = w ? 24 : 32, stripY = SCR_H - 4 - stripH;
  // the slide: the old item leaves, the new one comes in from the side you moved
  float sp = menuSlideT ? clampf(since(now, menuSlideT) / 180.0f, 0, 1) : 1;
  cv.setClipRect(4, 26, SCR_W - 8, stripY - 26 - 10);
  if (sp < 1) {
    int dx = (int)((1 - sp) * SCR_W) * menuSlideDir;
    drawMenuItem(menuIds[clampi(menuPrev, 0, n - 1)], dx - SCR_W * menuSlideDir, now);
    drawMenuItem(menuIds[menuSel], dx, now);
  } else drawMenuItem(menuIds[menuSel], 0, now);
  cv.clearClipRect();
  // dots (at most 12 shown)
  int dn = imin(n, 12), d0 = imax(0, imin(menuSel - 6, n - dn));
  int dy = stripY - 7, dx0 = SCR_W / 2 - (dn - 1) * 5;
  for (int i = 0; i < dn; i++) {
    int idx = d0 + i;
    if (idx == menuSel) cv.fillCircle(dx0 + i * 10, dy, 3, C_GOLD); else cv.fillCircle(dx0 + i * 10, dy, 2, C_DIM);
  }
  if (w) { cv.fillTriangle(8, 58, 13, 52, 13, 64, C_DIM); cv.fillTriangle(SCR_W - 8, 58, SCR_W - 13, 52, SCR_W - 13, 64, C_DIM); }
  drawRiderStrip(now, stripY, stripH);
}
void menuMove(int d, uint32_t now) {
  int n = menuCount();
  menuPrev = menuSel;
  menuSel = (menuSel + d + n) % n;
  menuSlideDir = d > 0 ? -1 : 1;
  menuSlideT = now;
  PLAY(J_CLICK);
}
void startCalib(int ret);
void startGameMenu(int g);
void goDeepSleep();
void openStatus() { mode = M_STATUS; modeStart = nowMs(); aboutPage = 0; }
void openAbout() { mode = M_ABOUT; modeStart = nowMs(); aboutPage = 0; aboutHelmet = (int)rnd(6); aboutFact = (int)rnd(3); secretHoldT = 0; secretBuf[0] = 0; }
extern bool jDirty;
void openJournal() { mode = M_JOURNAL; modeStart = nowMs(); jPage = 0; jView = 0; jDirty = true; }
void openWard() { mode = M_WARD; modeStart = nowMs(); wardSel = 0; wardMsg[0] = 0; }
void menuPick(uint32_t now) {
  PLAY(J_PICK);
  int id = menuIds[menuSel];
  if (menuId == 0) {
    switch (id) {
      case MI_GAMES: if (stage < 1 || dead) { PLAY(J_NO); toast("Hatch the acorn first!"); goMain(); } else openMenu(1); break;
      case MI_STATUS: openStatus(); break;
      case MI_JOURNAL: openJournal(); break;
      case MI_WARD: if (stage < 1 || dead) { PLAY(J_NO); } else openWard(); break;
      case MI_SETTINGS: openMenu(2); break;
      case MI_POWER: openMenu(3); break;
      case MI_NEW: confirmStep = 0; confirmSel = 0; mode = M_CONFIRM; modeStart = now; break;
      case MI_ABOUT: openAbout(); break;
      case MI_MEET: if (bleOn) { stopMeet(false); closeMenus(); } else startMeet(); break;
      case MI_LINK: if (friendNear()) openMenu(4); else { PLAY(J_NO); toast(bleOn ? "No friend nearby yet. They need MEET-UP on too." : "Turn on MEET-UP first (MENU > MEET-UP)."); } return;
      default: closeMenus(); break;
    }
  } else if (menuId == 1) {
    if (id < 0) { openMenu(0); return; }
    if (gameBlocked(id)) { PLAY(J_NO); return; }
    startGameMenu(id);
  } else if (menuId == 4) {
    if (id < 0) { openMenu(0); menuSel = MI_LINK_POS; return; }
    startLink(id - 100);
  } else if (menuId == 2) {
    switch (id) {
      case SI_VOL: volume = (volume + 1) % 6; applyVolume(); PLAY(J_SQUEAK); break;
      case SI_BRI: briIdx = briIdx % 4 + 1; curBright = -1; break;
      case SI_LEVEL: difficulty = (difficulty + 1) % 3; break;
      case SI_MUSIC: musicSetting = !musicSetting; if (!musicSetting) stopMusic(); break;
      case SI_ALERTS: sleepAlerts = !sleepAlerts; break;
      case SI_SCREEN: screenMode = (screenMode + 1) % 4; saveSettings();
                      if (screenMode == 0 && !turnSet) { startTurn(0); return; }
                      applyRotation(desiredRot()); break;
      case SI_TILT: calGame = -1; startCalib(0); return;
      case SI_TURN: startTurn(0); return;
      case SI_FLIP: cpFlip = !cpFlip; applyRotation(cpRotation()); break;
      case SI_SPEED: PLAY(J_NO); toast("Game speed is picked at New Game."); break;
      default: saveSettings(); openMenu(0); menuSel = MI_SETTINGS; return;
    }
    saveSettings();
  } else {
    if (id == 0) goDeepSleep();
    else if (id == 1) { saveGame(); ESP.restart(); }
    else { openMenu(0); menuSel = MI_POWER; }
  }
}
void updateMenu(uint32_t now) {
  if (evTop) { closeMenus(); return; }
  if (evChord) { if (menuId == 0) closeMenus(); else { if (menuId == 4) { openMenu(0); menuSel = MI_LINK_POS; return; } int back = menuId == 1 ? MI_GAMES : menuId == 2 ? MI_SETTINGS : MI_POWER; openMenu(0); menuSel = back; } return; }
  if (evBc) menuMove(1, now);
  if (evBh) menuMove(-1, now);
  if (evAc || evAh) menuPick(now);
}

// ============================================================ NEW GAME (and first start)
void showOpening() {
  queueCard("A warm acorn",
            "After a big rain on the Black River Trail, one of Nutty's old hiding spots washed open. Nutty was famous for forgetting where he buried his acorns... and one is still there. It's warm!",
            "", 4, 3);
  fam.explained |= (1 << EX_NUTTY);
}
void updateConfirm(uint32_t now) {
  bool firstStart = confirmStep >= 10;
  if ((evChord || evTop) && !firstStart) { openMenu(0); menuSel = MI_NEW; return; }
  if (evBc || evBh) { confirmSel = 1 - confirmSel; PLAY(J_CLICK); }
  if (!(evAc || evAh)) return;
  PLAY(J_PICK);
  if (confirmStep == 0 || confirmStep == 1) {
    if (confirmSel == 0) { openMenu(0); menuSel = MI_NEW; return; }
    confirmStep++; confirmSel = 1;
    return;
  }
  // step 2 or 10: choose the game speed (0 = Fast, 1 = Normal)
  newFamily(confirmSel == 0 ? 0 : 1);
  waitedForYou = false;
  goMain();
  showOpening();
}
// two choice buttons: side by side on a wide screen, stacked on a tall one
void drawTwoButtons(const char* a, const char* b, const char* subA, const char* subB, int yWide, int yTall) {
  bool w = isWideScreen();
  bool sub = subA != nullptr;
  int bh = sub ? 26 : 22, bw = w ? (sub ? 92 : 80) : SCR_W - 20, gap = w ? 12 : 8;
  for (int i = 0; i < 2; i++) {
    int x = w ? (SCR_W - (bw * 2 + gap)) / 2 + i * (bw + gap) : 10;
    int y = w ? yWide : yTall + i * (bh + gap);
    cv.fillRoundRect(x, y, bw, bh, 6, i == confirmSel ? C_MENUHI : rgb(30, 60, 45));
    if (i == confirmSel) cv.drawRoundRect(x, y, bw, bh, 6, TFT_YELLOW);
    textCX(i == 0 ? a : b, x + bw / 2, y + (sub ? 5 : 7), 1, C_CREAM);
    if (sub) textCX(i == 0 ? subA : subB, x + bw / 2, y + 15, 1, C_DIM);
  }
}
void drawConfirm(uint32_t now) {
  drawSignBg();
  bool speed = (confirmStep == 2 || confirmStep >= 10);
  drawTitleBar(confirmStep >= 10 ? "WELCOME!" : "NEW GAME", C_SIGNBAR, 1);
  char b[200];
  if (confirmStep == 0) snprintf(b, sizeof(b), "This erases the whole Nutty family, the Journal and all scores, and starts over from a new acorn.");
  else if (confirmStep == 1) snprintf(b, sizeof(b), "Are you really sure? This cannot be undone.");
  else if (confirmStep == 2) snprintf(b, sizeof(b), "Pick the game speed. It stays for this whole family.");
  else snprintf(b, sizeof(b), "Welcome to the Black River Trail! Pick the game speed. It stays for this whole family.");
  bool w = isWideScreen();
  drawWrap(b, SCR_W / 2, w ? 32 : 40, 1, C_CREAM, SCR_W - 20);
  if (speed) drawTwoButtons("Fast", "Normal", "for testing", "real pet pace", 84, 136);
  else drawTwoButtons("No", "Yes", nullptr, nullptr, 84, 140);
  textC(DEV("\x1B\x1A move   Enter: pick", "SIDE move  FRONT pick"), SCR_H - 16, 1, C_DIM);
}

// ============================================================ STATUS
void drawStatus(uint32_t now) {
  static const char* const tFUR[3] = {"red", "gray", "black"};
  static const char* const tSN[4] = {"Spring", "Summer", "Fall", "Winter"};
  drawSignBg();
  drawTitleBar(aboutPage == 0 ? "STATUS" : aboutPage == 1 ? "TODAY" : "BATTERY", C_SIGNBAR, -1);
  bool w = isWideScreen();
  char b[60];
  if (aboutPage == 0) {
    int px = w ? 12 : SCR_W / 2 - 30, py = 30, pw = 60, ph = w ? 60 : 56;
    drawCardPic(0, px, py, pw, ph, now);
    int tx = w ? 80 : 12, ty = w ? 30 : 92;
    if (stage == 0) { textAt("A mystery acorn.", tx, ty, 1, C_CREAM); textAt("Tap it to hatch!", tx, ty + 12, 1, C_CREAM); }
    else {
      snprintf(b, sizeof(b), "%s Nutty", petName()); textAt(b, tx, ty, 1, C_GOLD);
      snprintf(b, sizeof(b), "Generation %d", fam.generation); textAt(b, tx, ty + 11, 1, C_CREAM);
      snprintf(b, sizeof(b), "%s, %s fur", isGirl ? "Girl" : "Boy", tFUR[fur]); textAt(b, tx, ty + 22, 1, C_CREAM);
      if (dead) snprintf(b, sizeof(b), "Passed away"); else if (isElder()) snprintf(b, sizeof(b), w ? "Grey whiskers, day %d" : "Grey, day %d", ageDays()); else snprintf(b, sizeof(b), "%s, day %d", stageName(), ageDays());
      textAt(b, tx, ty + 33, 1, C_CREAM);
      textAt("Health", tx, ty + 44, 1, C_CREAM);
      for (int i = 0; i < 3; i++) drawHeart(tx + 44 + i * 11, ty + 47, i < hearts() ? C_RED : rgb(70, 70, 70));
      snprintf(b, sizeof(b), "Nuts %d", nuts); textAt(b, tx, ty + 55, 1, C_NUTL);
    }
    int sy = w ? 96 : 160;
    float v[4] = {hunger, happy, cleanS, energy};
    static const char* const tL[4] = {"Hunger", "Happy", "Clean", "Energy"};
    uint16_t c[4] = {COL_HUNGER, COL_HAPPY, COL_CLEAN, COL_ENERGY};
    for (int i = 0; i < 4; i++) {
      int col = w ? i % 2 : 0, row = w ? i / 2 : i;
      int x = 12 + col * (SCR_W / 2 - 6), y = sy + row * 13;
      drawStatIcon(i, x + 4, y + 4, c[i]);
      textAt(tL[i], x + 12, y, 1, C_CREAM);
      int bx = x + 56, bw = (w ? SCR_W / 2 - 6 : SCR_W - 12) - 62;
      cv.drawRect(bx, y, bw, 8, C_DIM);
      cv.fillRect(bx + 1, y + 1, (int)(v[i] * (bw - 2) / 100), 6, c[i]);
    }
  } else if (aboutPage == 2) {
    drawBatteryPage(now);
  } else {
    int y = 32;
    static const char* const tWN[6] = {"Clear", "Rain", "Fog", "Thunderstorm", "Snowing", "Rainbow"};
    static const char* const tCN[4] = {"Quiet day", "Normal day", "Nice day", "Holiday!"};
    snprintf(b, sizeof(b), "%s, trail day %d", tSN[lSeason], worldDay() % SEASON_DAYS + 1); textAt(b, 12, y, 1, C_CREAM); y += 12;
    snprintf(b, sizeof(b), "Weather: %s", tWN[clampi(lWeather, 0, 5)]); textAt(b, 12, y, 1, C_CREAM); y += 12;
    snprintf(b, sizeof(b), "%s%s", snowedIn ? "Snowed in" : tCN[crowd], meltDay ? " (melt day)" : ""); textAt(b, 12, y, 1, C_CREAM); y += 12;
    if (w) snprintf(b, sizeof(b), "At %s", inDen() ? "the den" : PLACE_NAMES[place]);
    else snprintf(b, sizeof(b), "At: %s", inDen() ? "the den" : PLACE_SHORT[place]); textAt(b, 12, y, 1, C_CREAM); y += 12;
    capCheck();
    snprintf(b, sizeof(b), "Nuts today: %d left", imax(0, dayCap() - pet.nutsToday)); textAt(b, 12, y, 1, C_NUTL); y += 12;
    snprintf(b, sizeof(b), "Nest: %d%% cozy", cozy()); textAt(b, 12, y, 1, C_CREAM); y += 12;
    snprintf(b, sizeof(b), "Speed: %s", fam.speed ? "Normal" : "Fast"); textAt(b, 12, y, 1, C_DIM);
  }
  textAt(DEV("\x1A more", "SIDE: more"), 12, footLeftY(), 1, C_DIM);
  drawOkHint(DEV("Enter: back", "FRONT: back"));
}
void updateStatus() {
  if (evTop) { closeMenus(); return; }
  if (evBc) { aboutPage = (aboutPage + 1) % 3; PLAY(J_CLICK); }        // STATUS, TODAY, BATTERY
  if (evBh) { aboutPage = (aboutPage + 2) % 3; PLAY(J_CLICK); }
  if (evAc || evAh || evChord) { openMenu(0); menuSel = MI_STATUS; }
}

// ============================================================ ABOUT (and the secret restart)
#define ABOUT_N 13
#define ABOUT_VERSION 8     // the page with the secret restart
static const char* const HELMET_LINES[6] = {"In real life, he always wears his helmet.", "Always wear your helmet when you ride your bike!",
  "Squirrel Hunter XP never rides without his helmet.", "Helmet first, then funzzies!", "Real riders wear helmets. Squirrel Hunter XP does!",
  "No helmet, no ride. That's the Squirrel Hunter XP rule!"};
static const char* const FACT_LINES[3] = {"When he's not on the trail, Squirrel Hunter XP is flying the Apache in a simulator.",
  "Squirrel Hunter XP dreams of being an Apache pilot.", "Bad weather? Squirrel Hunter XP is inside, flying his Apache."};
void drawPlayIcon(int x, int y, int s) {
  cv.fillRoundRect(x, y, 15 * s, 10 * s, 3 * s, C_RED);
  cv.fillTriangle(x + 5 * s, y + 2 * s, x + 5 * s, y + 8 * s, x + 11 * s, y + 5 * s, TFT_WHITE);
}
void drawAboutPage(uint32_t now);
// The About pages always draw in daytime and clear weather (fix #27, 12/9): at night the Apache was only its
// nav lights and the e-bike's headlight beam looked like a brown arm sticking out the front.
void drawAbout(uint32_t now) {
  int sT = tint, sW = weather; bool sS = snapSnow;
  tint = 0; weather = 0; snapSnow = false;
  drawAboutPage(now);
  tint = sT; weather = sW; snapSnow = sS;
}
void drawAboutPage(uint32_t now) {
  drawSignBg();
  static const char* const tT[ABOUT_N] = {"ABOUT", "WHY THE BLACK RIVER?", "THE NEIGHBORHOOD", "SQUIRREL HUNTER XP", "RIDE SAFE!", "THE -IES WORDS", "SQIGGLE",
                                          "FUN FACT", "VERSION", "CREDITS", "CREDITS", "INSPIRED BY", "SPECIAL THANKS"};
  drawTitleBar(tT[aboutPage], C_SIGNBAR, -1);
  char pg[8]; snprintf(pg, sizeof(pg), "%d/%d", aboutPage + 1, ABOUT_N);
  if (isWideScreen() || (int)strlen(tT[aboutPage]) * 6 + 40 < SCR_W) textR(pg, SCR_W - 10, 10, 1, C_DIM);   // tall + long title: no room for the page number
  bool w = isWideScreen();
  int cx = SCR_W / 2, tw = SCR_W - 20, y = 32;
  switch (aboutPage) {
    case 0: {
      int g = w ? 92 : 100;
      cv.fillRoundRect(10, 28, SCR_W - 20, g - 26, 5, C_SKY);
      cv.fillRect(10, g - 8, SCR_W - 20, 10, C_PAVE);
      shxpWalk(w ? 60 : 36, g, 0, 0, 0);
      drawShxpBike(w ? 168 : 96, g, -1, 0, 0, 0, now);
      y = g + 6;
      textC("Squirrelgotchi", y, 1, C_ORANGE);
      textC("by Squirrel Hunter XP", y + 11, 1, C_CREAM);
      drawPlayIcon(cx - 30, y + 23, 1); textAt("YouTube", cx - 10, y + 24, 1, C_CREAM);
      break;
    }
    case 1: drawWrap("Squirrelgotchi is a Tamagotchi-style pet game based on the Squirrel Hunter XP YouTube channel. It's set on the Black River Trail in Watertown, NY, where Squirrel Hunter XP hangs out. Fort Drum is right next door: that's why helicopters fly over, and why your squirrel visits the edge of the base.",
                     cx, w ? 28 : y, 1, C_CREAM, tw); break;
    case 2: y = drawWrap("Welcome to the Watertown neighborhood!", cx, y, 1, C_GOLD, tw) + 4;
            drawWrap("Your squirrel explores the common areas around town: the trail, the river, downtown, Thompson Park and more. Each one is a real spot in the neighborhood.",
                     cx, y, 1, C_CREAM, tw); break;
    case 3: {                                            // who is Squirrel Hunter XP?
      if (w) {                                              // today and Army days, side by side
        shxpPortrait(8, y, 2);  shxpArmyPortrait(44, y, 2);
        textCX("Today", 24, y + 42, 1, C_DIM); textCX("Army", 60, y + 42, 1, C_DIM);
        drawWrap(EX_TEXT[EX_SHXP], 84 + (SCR_W - 90) / 2, y, 1, C_CREAM, SCR_W - 92);
      } else {
        shxpPortrait(cx - 52, y, 3); shxpArmyPortrait(cx + 4, y, 3);
        textCX("Today", cx - 28, y + 62, 1, C_DIM); textCX("Army days", cx + 28, y + 62, 1, C_DIM);
        drawWrap(EX_TEXT[EX_SHXP], cx, y + 76, 1, C_CREAM, tw);
      }
      break;
    }
    case 4: y = drawWrap("Squirrel Hunter XP rides in a squirrel hat in this game for funzzies.", cx, y, 1, C_CREAM, tw);
            cv.fillEllipse(cx, y + 14, 14, 9, rgb(40, 120, 200)); cv.drawFastHLine(cx - 10, y + 12, 20, TFT_WHITE);
            drawWrap(HELMET_LINES[aboutHelmet], cx, y + 30, 1, C_GOLD, tw); break;
    case 5: y = drawWrap("Squirrel Hunter XP adds -ies to make words more fun!", cx, y, 1, C_CREAM, tw);
            drawWrap("snackies  splashies  zoomies  flippies  funzzies!", cx, y + 8, w ? 2 : 1, C_GOLD, tw); break;
    case 6: textC("SQIGGLE", y, 2, C_GOLD); textC("/skwig-ul/", y + 20, 1, C_DIM);
            y = drawWrap("A quick, playful wiggle, like a squirrel when you poke him!", cx, y + 34, 1, C_CREAM, tw);
            drawWrap("\"$ did a sqiggle!\"", cx, y + 4, 1, C_DIM, tw); break;
    case 7: drawApache(cx, y + 18, 1, now); drawWrap(FACT_LINES[aboutFact], cx, y + 40, 1, C_CREAM, tw); break;
    case ABOUT_VERSION: {
      textC("Squirrelgotchi", y + 2, w ? 2 : 1, C_GOLD);
      textC(GAME_VERSION, y + (w ? 20 : 14), 1, C_CREAM);
      drawWrap("Black River Trail - Watertown, NY", cx, y + 34, 1, C_CREAM, tw);
      if (secretHoldT) { int f = clampi((int)(since(now, secretHoldT) * 100 / 5000), 0, 100); cv.fillRect(20, SCR_H - 30, (SCR_W - 40) * f / 100, 3, C_DIM); }
      break;
    }
    case 9: y = drawWrap("Lead Creative Director\nGame Designer", cx, 30, 1, C_GOLD, tw);
            y = drawWrap("Squirrel Hunter XP", cx, y + 1, 1, C_CREAM, tw) + 5;
            y = drawWrap("Coin & Dice Boards: Squirrel Hunter XP", cx, y, 1, C_CREAM, tw) + 3;
            drawWrap("Playtesting: Squirrel Hunter XP", cx, y, 1, C_CREAM, tw); break;
    case 10: y = drawWrap("Programming, Art & Music", cx, 30, 1, C_GOLD, tw);
            y = drawWrap("Claude (AI by Anthropic), directed by Squirrel Hunter XP", cx, y + 1, 1, C_CREAM, tw) + 6;
            drawWrap("Funzzies Wording System (c) 2025-2026 Squirrel Hunter XP", cx, y, 1, C_CREAM, tw); break;
    case 11: y = drawWrap("Inspired by Tamagotchi", cx, 30, 1, C_GOLD, tw) + 4;
             y = drawWrap("Tamagotchi is a registered trademark of BANDAI Co., Ltd. (c) BANDAI / WiZ", cx, y, 1, C_CREAM, tw) + 4;
             drawWrap("Squirrelgotchi is a fan-made game, not affiliated with or endorsed by BANDAI.", cx, y, 1, C_DIM, tw); break;
    default:
      y = drawWrap("the 10th Combat Aviation Brigade and the 277th Aviation Support Battalion", cx, 30, 1, C_GOLD, tw) + 5;
      y = drawWrap("the Black River Trail, Watertown, NY, and our neighbors at Fort Drum", cx, y, 1, C_CREAM, tw) + 5;
      drawWrap("Climb to Glory!", cx, y, 1, C_GOLD, tw);
      break;
  }
  if (aboutPage == 1 && w) return;                      // the long "Why the Black River?" text needs the whole screen
  textAt(DEV("\x1A next", "SIDE: next"), 12, footLeftY(), 1, C_DIM);
  drawOkHint(DEV("Enter: back", "FRONT: back"));
}
void startSecret();
void updateAbout(uint32_t now) {
  if (evTop) { closeMenus(); return; }
  if (aboutPage == ABOUT_VERSION) {       // the secret restart: hold A+B for 5 seconds (Cardputer: type "acorn")
    bool both = !IS_CARDPUTER && M5.BtnA.isPressed() && M5.BtnB.isPressed();
    if (both) { if (!secretHoldT) secretHoldT = now; else if (since(now, secretHoldT) > 5000) { secretHoldT = 0; startSecret(); return; } }
    else secretHoldT = 0;
    if (evKey) {
      int l = (int)strlen(secretBuf);
      if (l >= 5) { memmove(secretBuf, secretBuf + 1, 5); l = 4; }
      secretBuf[l] = evKey; secretBuf[l + 1] = 0;
      if (strcmp(secretBuf, "acorn") == 0) { secretBuf[0] = 0; startSecret(); return; }
    }
    if (both) return;
  }
  if (evChord && !IS_CARDPUTER) return;   // chord is part of the secret hold here
  if (evChord) { openMenu(0); menuSel = MI_ABOUT; return; }
  if (evBc) { aboutPage = (aboutPage + 1) % ABOUT_N; PLAY(J_CLICK); }
  if (evBh) { aboutPage = (aboutPage + ABOUT_N - 1) % ABOUT_N; PLAY(J_CLICK); }
  if (evAc || evAh) { openMenu(0); menuSel = MI_ABOUT; }
}
void startSecret() {
  if (stage < 1 || dead || pet.dying) { PLAY(J_NO); toast("Not right now."); return; }
  if (pet.restartUsed) { PLAY(J_NO); toast("The restart was already used for $."); return; }
  confirmStep = 0; confirmSel = 0; mode = M_SECRET; modeStart = nowMs(); PLAY(J_PICK);
}
void updateSecret() {
  if (evChord || evTop) { openAbout(); aboutPage = ABOUT_VERSION; return; }
  if (evBc || evBh) { confirmSel = 1 - confirmSel; PLAY(J_CLICK); }
  if (!(evAc || evAh)) return;
  if (confirmSel == 0) { openAbout(); aboutPage = ABOUT_VERSION; return; }
  if (confirmStep == 0) { confirmStep = 1; confirmSel = 0; PLAY(J_PICK); return; }
  // load the checkpoint saved when this acorn appeared: same name, same destiny
  if (loadCheckpoint()) {
    pet.restartUsed = 1;
    stage = 0; hatchTaps = 0; hatchIsLegacy = fam.generation > 1;
    saveGame();
    dayDone = worldDay();
    PLAY(J_TAP);
    goMain();
    toast("Back to the acorn. One restart per squirrel.");
  } else { PLAY(J_NO); goMain(); }
}
void drawSecret(uint32_t now) {
  drawSignBg();
  drawTitleBar("RESTART SQUIRREL", K_OOPS, 2);
  char b[160];
  if (confirmStep == 0) snprintf(b, sizeof(b), "Restart %s from the acorn? Everything %s earned will be lost. You only get this once per squirrel.", petName(), petName());
  else snprintf(b, sizeof(b), "Really sure? It's like losing an unsaved game.");
  drawWrap(b, SCR_W / 2, 34, 1, C_CREAM, SCR_W - 20);
  drawTwoButtons("No", "Yes", nullptr, nullptr, 88, 150);
}
// hidden factory reset (hold A+B at power-on)
void updateWipe() {
  if (evBc || evBh) { confirmSel = 1 - confirmSel; PLAY(J_CLICK); }
  if (!(evAc || evAh)) return;
  if (confirmSel == 1) { eraseEverything(); ESP.restart(); }
  mode = M_SPLASH; modeStart = nowMs();
}
void drawWipe(uint32_t now) {
  drawSignBg();
  drawTitleBar("ERASE EVERYTHING?", K_OOPS, 2);
  drawWrap("This erases the whole Nutty family, the Journal, scores AND all settings. For a brand-new owner.", SCR_W / 2, 34, 1, C_CREAM, SCR_W - 20);
  drawTwoButtons("Keep it", "Erase", nullptr, nullptr, 88, 150);
}

// ============================================================ CREDITS ROLL (once, at Generation 5)
void drawRoll(uint32_t now) {
  drawSignBg();
  static const char* const tL[] = {"SQUIRRELGOTCHI", "", "The Nutty family", "has reached", "Generation 5!", "", "Created & Directed by", "Squirrel Hunter XP", "",
    "Game Design", "Squirrel Hunter XP", "", "Original Coin & Dice Boards", "Squirrel Hunter XP", "", "Playtesting", "Squirrel Hunter XP", "",
    "Code, Art & Music", "created using Claude AI", "", "Special Thanks", "the Black River Trail", "Watertown, NY", "our neighbors at Fort Drum", "", "Climb to Glory!", "To the top!"};
  int n = sizeof(tL) / sizeof(tL[0]);
  int off = (int)(since(now, modeStart) / 40);
  bool w = isWideScreen();
  int stripH = w ? 24 : 32, stripY = SCR_H - 4 - stripH;
  cv.setClipRect(4, 6, SCR_W - 8, stripY - 8);
  for (int i = 0; i < n; i++) {
    int y = stripY - off + i * 12;
    if (y < -10 || y > stripY) continue;
    bool head = (i == 0 || i == 4);
    textC(tL[i], y, 1, head ? C_GOLD : (i > 0 && tL[i - 1][0] == 0 ? C_DIM : C_CREAM));
  }
  cv.clearClipRect();
  drawRiderStrip(now, stripY, stripH);
}
void updateRoll(uint32_t now) {
  if (since(now, modeStart) > 16000 || evAc || evChord || evTop) {
    stopMusic(); goMain();
    char b[160]; snprintf(b, sizeof(b), "The acorn is warm... Generation %d of the Nutty family.", fam.generation);
    queueCard("A new acorn", b, "", 4, 3);
  }
}

// ============================================================ TITLE SCREEN
static const char* const TICKER = "  *  Welcome to the Black River Trail  *  Welcome to the Watertown neighborhood  *  Watertown, New York  *  Neighbors of Fort Drum  *  Climb to Glory! To the top!  *  Dragons, Knighthawks and Phoenix fly here  *  Special thanks to the 10th Combat Aviation Brigade and the 277th Aviation Support Battalion  ";
uint32_t titleHeliSeed = 0;
void drawSplash(uint32_t now) {
  useLiveScene();
  if (snowGround) snapSnow = true;
  tint = 0; weather = lWeather == 4 ? 4 : 0;
  bool w = isWideScreen();
  int gy = w ? 92 : 168;
  setScene(0, gy, gy);
  drawPlace(1, now / 30.0f, now);
  if (titleHeliSeed % 15 == 0) drawApache((int)((now / 20) % (SCR_W + 120)) - 60, 50, 1, now);
  // Squirrel Hunter XP rides back and forth; the acorn sqiggles as he passes
  int per = 8000; uint32_t k = now % (per * 2); int dir = k < (uint32_t)per ? 1 : -1;
  float p = (k % per) / (float)per;
  int rx = dir > 0 ? (int)(p * (SCR_W + 80)) - 40 : SCR_W + 40 - (int)(p * (SCR_W + 80));
  int ax = SCR_W / 2;
  drawAcorn(ax, gy, now, 0, abs(rx - ax) < 30 ? 3 : 0);
  if (abs(rx - ax) < 30) drawSkiggles(ax + 18, gy - 26, now);
  drawShxpBike(rx, gy + 2, dir, 0, 0, 0, now);
  drawWeather(now);
  // title box + ticker
  if (w) { cv.fillRoundRect(SCR_W / 2 - 92, 4, 184, 26, 8, C_MENU); textC("Squirrelgotchi", 10, 2, C_ORANGE); }
  else { cv.fillRoundRect(8, 4, SCR_W - 16, 44, 8, C_MENU); textC("Squirrel", 8, 2, C_ORANGE); textC("gotchi", 28, 2, C_ORANGE); }
  int ty = w ? 32 : 50;
  cv.fillRect(0, ty, SCR_W, 11, rgb(30, 40, 35));
  int tl = (int)strlen(TICKER) * 6, off = (int)((now / 30) % tl);
  cv.setClipRect(0, ty, SCR_W, 11);
  textAt(TICKER, -off, ty + 2, 1, C_CREAM); textAt(TICKER, -off + tl, ty + 2, 1, C_CREAM);
  cv.clearClipRect();
  // bottom: Squirrel Hunter XP, big, with the play button
  cv.fillRect(0, gy, SCR_W, SCR_H - gy, C_MENU);
  if (w) {
    int x0 = SCR_W / 2 - (19 + 18 * 12) / 2;
    drawPlayIcon(x0, gy + 10, 1);
    textAt("Squirrel Hunter XP", x0 + 19, gy + 8, 2, C_CREAM);
    if ((now / 900) % 2) textC(DEV("Press Enter to play", "Press FRONT to play"), gy + 30, 1, TFT_YELLOW);
    else textC(GAME_VERSION, gy + 30, 1, C_CREAM);
  } else {
    textC("Squirrel", gy + 4, 2, C_CREAM); textC("Hunter XP", gy + 21, 2, C_CREAM);
    drawPlayIcon(SCR_W / 2 - 15, gy + 40, 2);                 // the logo ends at gy+60, the words start at gy+62
    if ((now / 900) % 2) textC(DEV("Press Enter to play", "Press FRONT to play"), gy + 62, 1, TFT_YELLOW);
    else textC(GAME_VERSION, gy + 62, 1, C_CREAM);
  }
}
// ---------------------------------------------------------------- tilt setup
void startCalib(int ret) {
  enterPlayRotation();                                  // set up tilt the way you'll play
  calReturn = ret; calStep = 0; calT = nowMs(); calCount = 0; calTries = 0;
  for (int i = 0; i < 3; i++) calSum[i] = 0;
  calCandAxis = -1; calCandSign = 0; calHold = 0;
  mode = M_CALIB; modeStart = calT;
}
void startGameNow(int g);
void calibDone(bool ok) {
  if (!ok) tiltSkipped = true;
  saveSettings();
  if (calReturn == 1 && calGame >= 0) startGameNow(calGame);
  else openMenu(2);
}
// Which way is the tilt? Find the axis that moves most when tilted RIGHT,
// then check that tilting LEFT moves the same axis the other way.
bool calDetect(uint32_t now, int* axisOut, int* signOut) {
  int ba = 0; float bd = 0;
  for (int i = 0; i < 3; i++) { float d = fv[i] - calBase[i]; if (fabsf(d) > fabsf(bd)) { bd = d; ba = i; } }
  int sg = (bd >= 0) ? 1 : -1;
  if (fabsf(bd) > 0.35f && ba == calCandAxis && sg == calCandSign) {
    if (calHold == 0) calHold = now;
    if (since(now, calHold) > 350) { *axisOut = ba; *signOut = sg; return true; }
  } else {
    calCandAxis = (fabsf(bd) > 0.35f) ? ba : -1; calCandSign = sg; calHold = 0;
  }
  return false;
}
void updateCalib(uint32_t now) {
  if (evChord || evTop) { calibDone(false); return; }
  uint32_t tt = since(now, calT);
  int ax, sg;
  if (calStep == 0) {                                   // hold still: measure the resting position
    if (tt > 700) { for (int i = 0; i < 3; i++) calSum[i] += fv[i]; calCount++; }
    if (tt > 2000) {
      for (int i = 0; i < 3; i++) calBase[i] = calSum[i] / (float)imax(calCount, 1);
      calStep = 1; calT = now; calHold = 0; calCandAxis = -1; PLAY(J_CLICK);
    }
  } else if (calStep == 1) {                            // tilt RIGHT
    if (calDetect(now, &ax, &sg)) { calRAxis = ax; calRSign = sg; calStep = 2; calT = now; calHold = 0; PLAY(J_CLICK); }
    else if (tt > 12000) { calStep = 6; calT = now; PLAY(J_NO); }
  } else if (calStep == 2) {                            // back to the middle
    float d = fabsf(fv[calRAxis] - calBase[calRAxis]);
    if (d < 0.15f) { if (calHold == 0) calHold = now; if (since(now, calHold) > 300) { calStep = 3; calT = now; calHold = 0; calCandAxis = -1; PLAY(J_CLICK); } }
    else calHold = 0;
    if (tt > 8000) { calStep = 3; calT = now; calHold = 0; calCandAxis = -1; }
  } else if (calStep == 3) {                            // tilt LEFT: same axis, other direction
    if (calDetect(now, &ax, &sg)) {
      if (ax == calRAxis && sg == -calRSign) {
        int c = isWideScreen() ? 1 : 0;                 // saved for this screen direction
        tiltCalC[c] = true; tiltAxisC[c] = calRAxis; tiltSignC[c] = calRSign * rotFlip();
        syncTilt();
        calStep = 4; calT = now; PLAY(J_WIN);
      } else {
        calTries++;
        calStep = (calTries >= 3) ? 6 : 5; calT = now; PLAY(J_NO);
      }
    } else if (tt > 12000) { calStep = 6; calT = now; PLAY(J_NO); }
  } else if (calStep == 4) { if (tt > 1000) calibDone(true); }
  else if (calStep == 5) {                              // didn't match: try again
    if (tt > 1500) { calStep = 1; calT = now; calHold = 0; calCandAxis = -1; }
  } else { if (tt > 1800) calibDone(false); }
}
void drawCalib(uint32_t now) {
  drawSignBg();
  bool w = isWideScreen();
  drawTitle("Tilt setup", w ? 8 : 12, C_ORANGE);
  int yA = w ? 32 : 56, yB = w ? 45 : 70, yC = w ? 66 : 96, yArrow = w ? 94 : 130;
  int ax = SCR_W / 2 + (((now / 300) % 2) ? 10 : -4);
  if (calStep == 0) {
    drawWrap("Hold it the way you play and keep it still...", SCR_W / 2, w ? 32 : 50, 1, C_CREAM, SCR_W - 20);
    int fill = clampi((int)(since(now, calT) * 100 / 2000), 0, 100);
    int by = w ? 70 : 100;
    cv.drawRect(SCR_W / 2 - 50, by, 101, 10, TFT_WHITE);
    cv.fillRect(SCR_W / 2 - 49, by + 1, fill, 8, TFT_GREEN);
  } else if (calStep == 1) {
    textC("Tilt it to", yA, 1, TFT_WHITE);
    textC("the RIGHT", yB, 2, TFT_YELLOW);
    textC("Tilt like a steering wheel", yC, 1, C_CREAM);
    cv.fillTriangle(ax + 10, yArrow, ax, yArrow - 10, ax, yArrow + 10, TFT_YELLOW);
  } else if (calStep == 2) {
    textC("Good! Now back", yB - 6, 1, TFT_WHITE);
    textC("to the middle", yB + 8, 1, TFT_WHITE);
  } else if (calStep == 3) {
    textC("Now tilt it to", yA, 1, TFT_WHITE);
    textC("the LEFT", yB, 2, TFT_YELLOW);
    int bx = SCR_W / 2 - (((now / 300) % 2) ? 10 : -4);
    cv.fillTriangle(bx - 10, yArrow, bx, yArrow - 10, bx, yArrow + 10, TFT_YELLOW);
  } else if (calStep == 4) {
    textC("Got it!", yB, 2, TFT_GREEN);
  } else if (calStep == 5) {
    textC("Hmm, let's try", yB - 6, 1, TFT_YELLOW);
    textC("that again.", yB + 8, 1, TFT_YELLOW);
  } else {
    textC("No tilt found.", yB - 6, 1, TFT_YELLOW);
    if (IS_CARDPUTER) {
      textC("Use \x1B \x1A to move", yB + 8, 1, TFT_WHITE);
    } else {
      textC("FRONT=left SIDE=right", yB + 8, 1, TFT_WHITE);
    }
  }
  if (IS_CARDPUTER) {
    if (calStep <= 3) textC("Esc: skip, use keys", SCR_H - (w ? 16 : 30), 1, TFT_LIGHTGREY);
  } else {
    if (calStep <= 3) textC("FRONT+SIDE: skip", SCR_H - (w ? 16 : 30), 1, TFT_LIGHTGREY);
  }
}

// ============================================================ JOURNAL
// Two views: this squirrel, or the whole Nutty family. Only found things show.
#define JL_MAX 48
char jLines[JL_MAX][72];
int  jLineN = 0;
void jl(const char* s) { if (jLineN < JL_MAX) { strncpy(jLines[jLineN], s, 71); jLines[jLineN][71] = 0; jLineN++; } }
void buildJournalPage(int page) {
  jLineN = 0;
  char b[80];
  bool fam_ = jView == 1;
  if (page <= 5) {
    for (int i = 0; i < NJ; i++) {
      if (JOURNAL[i].page != page) continue;
      int c = fam_ ? fam.jcount[i] : pet.jcount[i];
      if (c == 0) continue;
      if (fam_ && fam.jfirstGen[i]) snprintf(b, sizeof(b), "%s x%d (first: gen %d)", JOURNAL[i].name, c, fam.jfirstGen[i]);
      else snprintf(b, sizeof(b), "%s x%d", JOURNAL[i].name, c);
      jl(b);
    }
    if (page == 2 && jLineN > 0) jl("Dragon (Apache): Nutty's favorite!");
  } else if (page == 6) {                         // games
    for (int g = 0; g < NG; g++) {
      int best = imax(fam.best[g][0], imax(fam.best[g][1], fam.best[g][2]));
      if (!fam_ && !knows(g)) continue;
      if (fam_ && best == 0 && !knows(g)) continue;
      if (best > 0) snprintf(b, sizeof(b), "%s %s (best %d)", GAMES[g].line1, GAMES[g].line2, best);
      else snprintf(b, sizeof(b), "%s %s", GAMES[g].line1, GAMES[g].line2);
      jl(b);
    }
  } else if (page == 7) {                         // nest (family home)
    snprintf(b, sizeof(b), "Nest stuff: %d pieces, %d%% cozy", fam.nestStuff, imin(100, fam.nestStuff * 6)); jl(b);
    for (int i = 0; i < NNEST; i++) if ((fam.nestTreasure >> i) & 1) jl(NEST_TREASURE[i]);
  } else if (page == 8) {                         // trail tips
    for (int i = 0; i < NTIPS; i++) if ((fam.tipFound[i / 8] >> (i % 8)) & 1) { snprintf(b, sizeof(b), "%s: %s", LESSONS[TIPS[i].lesson], TIPS[i].text); jl(b); }
  } else if (page == 9) {                         // trail facts
    for (int i = 0; i < NEX; i++) if (explained(i)) { jl(EX_TITLE[i]); jl(EX_TEXT[i]); }
  } else if (page == 10) {                        // the family tree
    jl("Nutty, Trail Legend");
    for (int i = 0; i < fam.treeN; i++) {
      const TreeEntry& e = fam.tree[i];
      static const char* const tCA[5] = {"", "hunger", "sadness", "old age", "sickness"};
      snprintf(b, sizeof(b), "Gen %d %s, %d days, %s%s%s", e.gen, NAMES[clampi(e.name, 0, NAME_COUNT - 1)], e.age, tCA[clampi(e.cause, 0, 4)],
               e.hl < NJ ? ". Saw: " : "", e.hl < NJ ? JOURNAL[e.hl].name : "");
      jl(b);
    }
    if (stage >= 1 && !dead) { snprintf(b, sizeof(b), "Gen %d %s (now)", fam.generation, petName()); jl(b); }
  } else {                                        // badges
    if (fam.badges & 1) jl("Trail Legend: every legendary seen!");
    if (fam.badges & 2) jl("Long Line: Generation 10!");
  }
  if (jLineN == 0) jl(page == 11 ? "No badges yet." : "Nothing here yet.");
  if (page <= 9 && page != 7) jl("More secrets hide on the trail...");
}
int jChunks[NJPAGE * 6][2];                       // page, first line
int jChunkN = 0;
bool jDirty = true;
int jLastW = 0;
void buildJournalIndex() {
  jChunkN = 0;
  bool w = isWideScreen();
  int maxH = SCR_H - 32 - 24, tw = SCR_W - 24;
  (void)w;
  for (int p = 0; p < NJPAGE; p++) {
    buildJournalPage(p);
    int line = 0;
    while (line < jLineN && jChunkN < NJPAGE * 6) {
      jChunks[jChunkN][0] = p; jChunks[jChunkN][1] = line; jChunkN++;
      int h = 0;
      while (line < jLineN) {
        int lh = wrapHeight(jLines[line], 1, tw) + 2;
        if (h + lh > maxH && h > 0) break;
        h += lh; line++;
      }
    }
  }
}
void drawJournal(uint32_t now) {
  drawSignBg();
  if (jDirty || jLastW != SCR_W) { buildJournalIndex(); jDirty = false; jLastW = SCR_W; }
  if (jPage >= jChunkN) jPage = 0;
  int p = jChunks[jPage][0], first = jChunks[jPage][1];
  int sub = 0, subs = 0;
  for (int i = 0; i < jChunkN; i++) if (jChunks[i][0] == p) { if (i < jPage) sub++; subs++; }
  char t[40];
  if (subs > 1) snprintf(t, sizeof(t), "%s %d/%d", JPAGES[p], sub + 1, subs); else snprintf(t, sizeof(t), "%s", JPAGES[p]);
  drawTitleBar(t, jView ? K_GOLD : C_SIGNBAR, -1);
  textR(jView ? "Family" : petName(), SCR_W - 10, 10, 1, C_DIM);
  buildJournalPage(p);
  int y = 30, tw = SCR_W - 24, maxY = SCR_H - 24;
  for (int i = first; i < jLineN; i++) {
    int lh = wrapHeight(jLines[i], 1, tw) + 2;
    if (y + lh > maxY && i > first) break;
    bool hint = strncmp(jLines[i], "More secrets", 12) == 0;
    cv.fillCircle(14, y + 3, 1, hint ? C_DIM : C_GOLD);
    drawWrapL(jLines[i], 18, y, 1, hint ? C_DIM : C_CREAM, tw - 6);
    y += lh;
  }
  textC(DEV("\x1A page  Enter: family/mine", "SIDE page FRONT switch"), SCR_H - 16, 1, C_DIM);
}
void updateJournal() {
  if (evTop || evChord) { if (evTop) closeMenus(); else { openMenu(0); menuSel = MI_JOURNAL; } return; }
  if (evBc) { jPage = (jPage + 1) % imax(1, jChunkN); PLAY(J_CLICK); }
  if (evBh) { jPage = (jPage + imax(1, jChunkN) - 1) % imax(1, jChunkN); PLAY(J_CLICK); }
  if (evAc || evAh) { jView = 1 - jView; jPage = 0; jDirty = true; PLAY(J_PICK); }
}

// ============================================================ WARDROBE
int wardList[NWARD + 1], wardN = 0;
bool wardInShop(int i) {
  if ((pet.owned >> i) & 1) return true;
  const Ward& w = WARD[i];
  if (w.tier == 5) return false;                      // legendary: earned only
  if (w.tier == 0 && stage < 1) return false;
  if (w.tier == 1 && stage < 2) return false;
  if (w.tier == 2 && stage < 3) return false;
  if (w.tier == 3 && !isElder()) return false;
  if (w.tier == 4 && (w.season != lSeason || stage < 1)) return false;
  return (int)(dr(40, i) % 100) < 55;                 // destiny: only some items in this squirrel's shop
}
void buildWard() { wardN = 0; for (int i = 0; i < NWARD; i++) if (wardInShop(i)) wardList[wardN++] = i; wardList[wardN++] = -1; }
// One thing per spot (fix #28, 12/9): putting on a new hat takes the old hat off.
// 0 = no spot (the plush rides along), 1 head, 2 eyes, 3 neck, 4 back, 5 body
static const uint8_t WARD_SLOT[23] = {1, 1, 3, 3, 2, 1, 3, 1, 4, 1, 1, 2, 5, 1, 1, 1, 1, 0, 3, 5, 5, 3, 1};
int wardSlot(int id) { return (id >= 0 && id < 23) ? WARD_SLOT[id] : 0; }
uint32_t wardWithItem(uint32_t worn, int id) {
  int sl = wardSlot(id);
  if (sl) for (int i = 0; i < NWARD; i++) if (i != id && wardSlot(i) == sl) worn &= ~(1u << i);
  return worn | (1u << id);
}
void drawWard(uint32_t now) {
  drawSignBg();
  buildWard();
  if (wardSel >= wardN) wardSel = wardN - 1;
  drawTitleBar("WARDROBE", C_SIGNBAR, -1);
  char nb[16]; snprintf(nb, sizeof(nb), "%d", nuts);
  drawSmallAcorn(SCR_W - 16 - (int)strlen(nb) * 6, 14, C_NUT); textR(nb, SCR_W - 10, 10, 1, C_NUTL);
  bool w = isWideScreen();
  int id = wardList[wardSel];
  int px = w ? 12 : SCR_W / 2 - 34, py = 30, pw = w ? 80 : 68, ph = w ? 70 : 60;
  cv.fillRoundRect(px, py, pw, ph, 6, C_SKY);
  cv.fillRect(px, py + ph - 12, pw, 12, C_TRAIL);
  uint32_t saveWorn = pet.worn;
  if (id >= 0 && !((pet.owned >> id) & 1)) pet.worn = wardWithItem(pet.worn, id);   // not yours yet: try it on
  // yours: the picture shows exactly what $ is wearing now
  setFur(fur);
  drawSquirrel(imax(1, stage), px + pw / 2, py + ph - 6, now, 4, 0, 0, 1);
  if (id == W_PLUSH && ((pet.owned >> id) & 1)) drawGiantSquirrel(px + pw - 10, py + ph - 6, now);
  pet.worn = saveWorn;
  int tx = w ? 100 : 12, ty = w ? 32 : 96, tw = SCR_W - tx - 12;
  int wardMsgY = SCR_H - 40;
  if (id < 0) { drawWrapL("Back to the menu", tx, ty, 1, C_CREAM, tw); }
  else {
    const Ward& it = WARD[id];
    int y = drawWrapL(it.name, tx, ty, longestWordFits(it.name, 2, tw) && wrapHeight(it.name, 2, tw) < 40 ? 2 : 1, C_CREAM, tw);
    char st[40];
    bool own = (pet.owned >> id) & 1, wear = (pet.worn >> id) & 1;
    if (wear) snprintf(st, sizeof(st), "Wearing it! %s: take off", DEV("Enter", "FRONT"));
    else if (own) snprintf(st, sizeof(st), "Yours! %s: wear", DEV("Enter", "FRONT"));
    else snprintf(st, sizeof(st), "%d nuts", it.price);
    int y2 = drawWrapL(st, tx, y + 4, 1, own ? TFT_GREEN : C_GOLD, tw);
    static const char* const tTN[6] = {"Baby", "Kid", "Grown-up", "Grey whiskers", "This season only", "Legendary"};
    textAt(tTN[it.tier], tx, y2 + 4, 1, C_DIM);
    wardMsgY = y2 + 16;
  }
  if (wardMsg[0]) drawWrapL(wardMsg, tx, wardMsgY, 1, TFT_YELLOW, tw);
  char cnt[10]; snprintf(cnt, sizeof(cnt), "%d / %d", wardSel + 1, wardN);
  textAt(cnt, 12, footLeftY(), 1, C_DIM);
  drawOkHint(DEV("Enter: buy/wear", "FRONT: buy/wear"));
}
void updateWard() {
  if (evTop) { closeMenus(); return; }
  if (evChord) { openMenu(0); menuSel = MI_WARD; return; }
  buildWard();
  if (evBc) { wardSel = (wardSel + 1) % wardN; wardMsg[0] = 0; PLAY(J_CLICK); }
  if (evBh) { wardSel = (wardSel + wardN - 1) % wardN; wardMsg[0] = 0; PLAY(J_CLICK); }
  if (!(evAc || evAh)) return;
  int id = wardList[wardSel];
  if (id < 0) { openMenu(0); menuSel = MI_WARD; return; }
  if ((pet.owned >> id) & 1) {
    if ((pet.worn >> id) & 1) { pet.worn &= ~(1u << id); snprintf(wardMsg, sizeof(wardMsg), "Took it off."); }
    else { uint32_t before = pet.worn; pet.worn = wardWithItem(pet.worn, id);
           snprintf(wardMsg, sizeof(wardMsg), (before & ~pet.worn) ? "Swapped! Looks great!" : "Looks great!"); }
    PLAY(J_PICK); saveGame(); return;
  }
  if (pet.buyDay == capPeriod()) { PLAY(J_NO); snprintf(wardMsg, sizeof(wardMsg), "One new thing a day!"); return; }
  if (nuts < WARD[id].price) { PLAY(J_NO); snprintf(wardMsg, sizeof(wardMsg), "Need %d more nuts", WARD[id].price - nuts); return; }
  nuts -= WARD[id].price;
  pet.owned |= (1u << id); pet.worn = wardWithItem(pet.worn, id); pet.buyDay = capPeriod();
  PLAY(J_WIN);
  snprintf(wardMsg, sizeof(wardMsg), "Looks great!");
  saveGame();
}

// ============================================================ GAMES: SHARED
// Age sets the size of a game, the Level setting moves it one step.
// step: 0..4  (0 = smallest/slowest).  Baby Normal = 0, Kid Normal = 1, Adult = 2, Grey = 3.
int gStep() {
  int base = ageTier() == 0 ? 0 : ageTier() == 1 ? 1 : ageTier() == 2 ? 2 : 3;
  int s = base + (difficulty == 0 ? -1 : difficulty == 2 ? 1 : 0);
  if (ageTier() == 0 && difficulty == 0) s = 0;
  return clampi(s, 0, 4);
}
bool babyAlwaysWins() { return ageTier() == 0 && difficulty != 2; }
bool usesTilt(int g) { return (g == G_WHACK && !IS_CARDPUTER) || g == G_CATCH || g == G_SNOW || g == G_SKI || (g == G_LOGHOP && ageTier() >= 2); }
void gameInit(int g);
void startGameNow(int g) {
  gId = g; gLevel = difficulty; gNutsWon = 0; gOver = false; gPaused = false; gGolden = false;
  energy = clampf(energy - GAMES[g].energy, 0, 100);       // paid when the game starts
  gPaid = GAMES[g].energy;
  mode = M_GAME;
  enterPlayRotation();
  takeSnapshot();
  gT0 = nowMs(); gLast = gT0; gTiltSum = 0; gTiltN = 0; gTiltBase = fv[tiltAxis];
  mode = M_GAME; modeStart = gT0;
  gameInit(g);
}
void startGameMenu(int g) {
  if (TEST_ALL_GAMES) energy = 100;                         // test mode: never too tired
  if (energy < GAMES[g].energy + 2) { PLAY(J_NO); goMain(); toast("Too tired! Rest first."); return; }
  if (usesTilt(g)) {
    int r = freeRot();
    bool wideGame = IS_CARDPUTER ? true : ((r & 1) == 1);
    if (!tiltCalC[wideGame ? 1 : 0] && !tiltSkipped && !IS_CARDPUTER) { calGame = g; startCalib(1); return; }
  }
  startGameNow(g);
}
// tilt: -1 .. 1 (0 in the middle). The middle is how it's held at the start.
float tiltValue() {
  if (!tiltCal) return 0;
  float tv = tiltSign * (fv[tiltAxis] - gTiltBase) / 0.40f;
  if (fabsf(tv) < 0.07f) tv = 0;
  return clampf(tv, -1, 1);
}
void tiltBaselineTick(uint32_t now) {      // average the first moments as the middle
  uint32_t t = since(now, gT0);
  if (t > 150 && t < 700) { gTiltSum += fv[tiltAxis]; gTiltN++; }
  if (t >= 700 && gTiltN > 0) { gTiltBase = gTiltSum / gTiltN; gTiltN = 0; }
}
int squirrelW() { return (stage <= 1) ? 30 : (stage == 2) ? 40 : 50; }
int squirrelH() { return (stage <= 1) ? 26 : (stage == 2) ? 34 : 42; }

// The end of every game: nuts within the allowance, Happy, a record, maybe a tip.
void gameEnd(const char* title, const char* line, int score, int rawNuts, int happyGain) {
  if (gOver) return;
  gOver = true;
  int n = rawNuts;
  if (difficulty == 2) n = (n * 5 + 3) / 4; else if (difficulty == 0) n = (n * 3) / 4;
  n = imin(n, gameCap(gId));
  int got = addNuts(n, gGolden);
  happy = clampf(happy + happyGain, 0, 100);
  registerPlay();
  if (pet.plays[gId] < 250) pet.plays[gId]++;
  bool rec = score > 0 && score > fam.best[gId][difficulty];
  if (rec) fam.best[gId][difficulty] = (uint16_t)imin(score, 60000);
  char body[200], res[40];
  snprintf(body, sizeof(body), "%s%s%s", line, rec ? "\nNEW BEST!" : "", (n > 0 && got < n) ? "\nPockets are full today!" : "");
  if (got > 0) snprintf(res, sizeof(res), "+%d nut%s, +%d Happy", got, got == 1 ? "" : "s", happyGain);
  else snprintf(res, sizeof(res), "+%d Happy", happyGain);
  PLAY(J_WIN);
  useLiveScene();
  saveGame();
  goMain();
  queueCard(title, body, res, 1, 100 + gId);
  if ((int)rnd(100) < 7) queueTip(GAMES[gId].tipLesson);
}
const char* winTitle() { return funzzy() ? "Funzzies!" : "Good game!"; }

// ---- the "Quit game?" pause (A+B on the StickS3, top-right button on the Cardputer)
void gameQuit();
void drawPause() {
  int w = 150, h = 62, x = (SCR_W - w) / 2, y = (SCR_H - h) / 2;
  cv.fillRoundRect(x - 3, y - 3, w + 6, h + 6, 8, C_WOOD);
  cv.fillRoundRect(x, y, w, h, 6, C_MENU);
  textCX("Quit game?", SCR_W / 2, y + 7, 1, C_CREAM);
  for (int i = 0; i < 2; i++) {
    int bx = x + 10 + i * 70, by = y + 24;
    cv.fillRoundRect(bx, by, 60, 18, 5, (int)gPauseSel == i ? C_MENUHI : rgb(30, 60, 45));
    if ((int)gPauseSel == i) cv.drawRoundRect(bx, by, 60, 18, 5, TFT_YELLOW);
    textCX(i ? "Yes" : "No", bx + 30, by + 5, 1, C_CREAM);
  }
  textCX(DEV("top button: keep playing", "you keep nuts earned"), SCR_W / 2, y + h - 12, 1, C_DIM);
}
bool updatePause() {                          // returns true while paused
  if (!gPaused) {
    if (evTop || evChord) { gPaused = true; gPauseSel = false; PLAY(J_CLICK); return true; }
    return false;
  }
  if (evTop) { gPaused = false; return true; }
  if (evChord) { gPaused = false; return true; }
  if (evBc || evBh) { gPauseSel = !gPauseSel; PLAY(J_CLICK); }
  if (evAc || evAh) { if (gPauseSel) { gPaused = false; gameQuit(); } else gPaused = false; }
  return true;
}
void gameHelp(const char* s) { cv.fillRect(0, SCR_H - 12, SCR_W, 12, rgb(20, 30, 25)); textC(s, SCR_H - 10, 1, C_DIM); }
void drawGameTop(const char* s) { textAt(s, 4, 3, 1, TFT_WHITE); }

// ============================================================ 0 CHIPMUNK SHELL GAME
// (also used by RACCOON MONTE, with picture cards instead of shells)
int shN = 3, shPos[4], shAt[4], shTarget = 0, shRound = 0, shWins = 0, shPhase = 0, shCursor = 0, shSwapA = 0, shSwapB = 0;
int shSwaps = 0, shSwapDone = 0, shBabyVar = 0, shGuess = -1, shCall = 0, shFake = 0;
uint32_t shT = 0, shSwapMs = 500;
bool shMonte = false, shIsFake = false;   // shIsFake: grey whiskers see fake-out swaps
// shAt[slot] = which shell/card is in that slot; shell 0 holds the acorn (monte: card shCall is the target)
int shSlotX(int slot) { int n = shN; int sp = (SCR_W - 30) / n; return 15 + sp / 2 + slot * sp; }
void shBeginRound(uint32_t now) {
  for (int i = 0; i < 4; i++) shAt[i] = i;
  int st = gStep();
  static const int8_t tSHN[4][3] = {{2, 2, 2}, {2, 3, 4}, {3, 4, 4}, {4, 4, 4}};   // Baby / Kid / Adult / Grey x Easy Normal Hard
  shN = tSHN[ageTier()][difficulty];
  if (shMonte) shN = 3;                                   // Monte: always 3 big cards
  shBabyVar = babyAlwaysWins() && !shMonte ? (int)rnd(4) : -1;
  if (shBabyVar == 0) shN = 1;
  static const int tSW[5] = {3, 5, 6, 8, 10};
  shSwaps = tSW[st] + (shRound > 2 ? 1 : 0);
  static const int tMS[5] = {650, 520, 420, 330, 260};
  shSwapMs = tMS[st] - shRound * 12;
  if (shMonte) shSwapMs += 180;                           // slower shuffles so you can follow the acorn
  shFake = (st >= 3) ? 1 : 0;
  shCall = 0;                                             // the raccoon always wants the acorn
  shPhase = 0; shT = now; shSwapDone = 0; shGuess = -1; shCursor = 0;
}
void shellInit(bool monte) { shMonte = monte; shRound = 1; shWins = 0; shBeginRound(nowMs()); }
void shNextSwap() {
  if (shN < 2) { shSwapA = shSwapB = 0; return; }
  shSwapA = (int)rnd(shN); shSwapB = (shSwapA + 1 + (int)rnd(shN - 1)) % shN;
  shIsFake = shFake && rnd(4) == 0;
}
int shTargetSlot() { for (int s = 0; s < shN; s++) if (shAt[s] == (shMonte ? shCall : 0)) return s; return 0; }
void shellUpdate(uint32_t now) {
  uint32_t t = since(now, shT);
  if (shPhase == 0) { if (t > (shMonte ? 1800u : 1300u)) { shPhase = 1; shT = now; shNextSwap(); } }
  else if (shPhase == 1) {
    if (shN < 2 || shSwapDone >= shSwaps) { shPhase = 2; shT = now;
      if (shBabyVar >= 1) shPhase = 5;                    // the funny accident for babies
      return; }
    if (t >= shSwapMs) {
      if (!shIsFake) { int tmp = shAt[shSwapA]; shAt[shSwapA] = shAt[shSwapB]; shAt[shSwapB] = tmp; }
      shSwapDone++; shT = now; shNextSwap(); beep(700 + (int)rnd(300), 20);
    }
  } else if (shPhase == 5) {                              // baby: the empty shell goes away
    if (t > 1600) {
      int keep = shTargetSlot();
      shAt[0] = shAt[keep]; shN = 1; shPhase = 2; shT = now; shCursor = 0;
    }
  } else if (shPhase == 2) {
    if (evBc) { shCursor = (shCursor + 1) % shN; PLAY(J_CLICK); }
    if (evBh) { shCursor = (shCursor + shN - 1) % shN; PLAY(J_CLICK); }
    if (evAc || evAh) {
      shGuess = shCursor;
      bool ok = shAt[shGuess] == (shMonte ? shCall : 0);
      if (ok) { shWins++; PLAY(J_REWARD); } else PLAY(J_NO);
      shPhase = 3; shT = now;
    }
  } else if (shPhase == 3) {
    if (t > 1500) {
      if (shRound >= 5) {
        char b[80]; snprintf(b, sizeof(b), "You found it %d of 5 times!", shWins);
        gameEnd(shWins >= 3 ? winTitle() : "Good try!", b, shWins, shWins, 8 + shWins * 2);
        return;
      }
      shRound++; shBeginRound(now);
    }
  }
}
int shellR() { return (!isWideScreen() && shN >= 4) ? 10 : 14; }        // smaller shells when 4 share a tall screen
void drawWalnutShell(int x, int y, bool lifted) {
  int r = shellR(), ry = r * 11 / 14;
  int ly = lifted ? -16 : 0;
  cv.fillEllipse(x, y - ry + 3 + ly, r, ry, rgb(70, 45, 25));
  cv.fillEllipse(x, y - ry + 2 + ly, r - 1, ry - 1, rgb(150, 105, 60));
  for (int i = -r + 6; i <= r - 6; i += 5) cv.drawLine(x + i, y - ry * 2 + 5 + ly, x + i + 2, y - 2 + ly, rgb(110, 75, 40));
  cv.fillRect(x - r - 1, y - 1 + ly, r * 2 + 2, 3, rgb(70, 45, 25));
}
void drawMonteCard(int x, int y, int pic, bool faceUp, bool lift) {
  int ly = lift ? -8 : 0;
  cv.fillRoundRect(x - 15, y - 40 + ly, 30, 40, 4, faceUp ? C_CREAM : rgb(60, 60, 70));
  cv.drawRoundRect(x - 15, y - 40 + ly, 30, 40, 4, C_DARK);
  if (!faceUp) { for (int i = 0; i < 4; i++) cv.drawLine(x - 10, y - 33 + i * 8 + ly, x + 10, y - 29 + i * 8 + ly, rgb(90, 90, 110)); return; }
  int cy = y - 20 + ly;
  if (pic == 0) drawBigAcorn(x, cy + 4, C_NUT);           // the acorn: big and easy to spot
  else if (pic == 1) { cv.fillEllipse(x, cy, 6, 10, rgb(140, 95, 50)); for (int i = -6; i <= 6; i += 4) cv.drawFastHLine(x - 5, cy + i, 11, rgb(100, 65, 35)); }   // pinecone
  else { drawLeaf(x - 3, cy - 2, C_MAPLE2); drawLeaf(x + 3, cy + 3, C_MAPLE2); }                                                         // leaves
}
void shellDraw(uint32_t now) {
  useSnapshot();
  bool w = isWideScreen();
  int gy = w ? SCR_H - 24 : SCR_H - 70;
  setScene(0, gy + 14, SCR_H);
  drawPlace(shMonte ? 2 : 0, 0, now);
  // the stump table
  cv.fillRoundRect(8, gy - 2, SCR_W - 16, 10, 4, C_TRUNK);
  cv.fillRect(SCR_W / 2 - 20, gy + 6, 40, SCR_H - gy, C_TRUNKD);
  bool squad = !shMonte && ageTier() >= 2;
  // the dealer
  if (shMonte) {                                          // a masked raccoon with a little vest
    int rx = SCR_W - 26, ry = w ? 34 : 60;
    cv.fillCircle(rx, ry, 11, rgb(120, 120, 125)); cv.fillRect(rx - 9, ry - 3, 18, 5, C_DARK);
    cv.fillCircle(rx - 4, ry - 1, 2, TFT_WHITE); cv.fillCircle(rx + 4, ry - 1, 2, TFT_WHITE);
    cv.fillTriangle(rx - 10, ry - 6, rx - 7, ry - 14, rx - 3, ry - 8, rgb(120, 120, 125));
    cv.fillTriangle(rx + 3, ry - 8, rx + 7, ry - 14, rx + 10, ry - 6, rgb(120, 120, 125));
    cv.fillRoundRect(rx - 9, ry + 9, 18, 14, 3, rgb(60, 110, 60));
  } else if (!squad) drawChip(SCR_W - 34, gy - 4, (now / 120) % 2 * 2);
  int targetShell = shMonte ? shCall : 0;
  for (int s = 0; s < shN; s++) {
    int x = shSlotX(s), y = gy;
    if (shPhase == 1 && (s == shSwapA || s == shSwapB) && shN >= 2) {
      float f = clampf(since(now, shT) / (float)shSwapMs, 0, 1);
      int other = (s == shSwapA) ? shSwapB : shSwapA;
      int x2 = shSlotX(other);
      x = shIsFake ? x + (int)((x2 - x) * 0.4f * sinf(f * 3.14f)) : x + (int)((x2 - x) * f);
      y -= (int)(sinf(f * 3.14f) * (s == shSwapA ? 14 : -6));
      if (squad) drawSquirrel(1, x, y - 2, now, 3, 0, 0, 0);     // the Squirrel Squad carries them
    }
    int item = shAt[s];
    bool showFace = (shPhase == 0) || shPhase == 3 || (shPhase == 5 && item != targetShell && shBabyVar == 3);
    if (shMonte) drawMonteCard(x, y, item, showFace, shPhase == 3 && s == shGuess);
    else {
      bool lift = (shPhase == 0) || shPhase == 3;
      if (lift && item == 0) drawSmallAcorn(x, y - 5, C_NUT);
      if (shPhase == 5 && item != 0) {
        float f = clampf(since(now, shT) / 1400.0f, 0, 1);
        if (shBabyVar == 1) { drawWalnutShell(x + (int)(f * 40), y + (int)(f * f * 60), false); continue; }    // off the ledge
        if (shBabyVar == 2) { int by = y - 30 - (int)(f * 60); drawBird(x + (int)(f * 70), by, (now / 90) % 2, C_JAY, rgb(40, 80, 170)); drawWalnutShell(x + (int)(f * 70), by + 22, false); continue; }
        if (shBabyVar == 3) { drawWalnutShell(x, y, true); continue; }                                       // sneeze flips it
      }
      int wob = (shPhase == 2 && ageTier() == 0 && item == 0) ? (int)(sinf(now * 0.02f) * 1.5f) : 0;
      drawWalnutShell(x + wob, y, lift);
    }
  }
  if (shPhase == 2 && shCursor < shN) {                   // the cursor: drawn LAST so nothing covers it
    int x = shSlotX(shCursor);
    int hw = shMonte ? 19 : shellR() + 5, top = shMonte ? gy - 45 : gy - shellR() * 2 - 4;
    uint16_t c = ((now / 300) % 2) ? TFT_YELLOW : C_GOLD;
    cv.drawRoundRect(x - hw, top, hw * 2, gy + 4 - top, 4, c);
    cv.drawRoundRect(x - hw + 1, top + 1, hw * 2 - 2, gy + 2 - top, 3, c);
  }
  char b[48];
  snprintf(b, sizeof(b), "Round %d/5  Found %d", shRound, shWins);
  drawGameTop(b);
  const char* cap = shPhase == 0 ? (shMonte ? "Remember the cards!" : "Watch the acorn!") : shPhase == 1 ? "Watch closely..." :
                    shPhase == 5 ? (shBabyVar == 1 ? "Ooopsies! It fell!" : shBabyVar == 2 ? "A blue jay took one!" : "Achoo!") :
                    shPhase == 2 ? "Pick one!" : (shAt[shGuess] == targetShell ? "Found it!" : "Not that one!");
  if (shMonte && shPhase >= 1 && shPhase <= 2) cap = "Find the acorn!";
  textC(cap, 16, 1, C_DARK);
  gameHelp(DEV("\x1B\x1A move  Enter: pick", "SIDE move FRONT pick"));
}

// ============================================================ 1 CHICKADEE MEMORY MATCH
int mN = 12, mCols = 3, mCard[16], mState[16];
int mCursor = 0, mFirst = -1, mSecond = -1, mMoves = 0, mPairs = 0, mPhase = 0;
uint32_t mT = 0;
int mStep(int from, int dir) { for (int k = 1; k <= mN; k++) { int i = (from + dir * k + mN * 2) % mN; if (mState[i] == 0) return i; } return from; }
void memInit() {
  static const int8_t tSZ[4][3] = {{4, 4, 6}, {6, 8, 12}, {8, 12, 16}, {12, 16, 16}};
  mN = tSZ[ageTier()][difficulty];
  if (isWideScreen()) mCols = mN / 2; else mCols = (mN >= 12) ? 4 : (mN == 8 ? 4 : (mN == 6 ? 3 : 2));
  for (int i = 0; i < mN; i++) { mCard[i] = i / 2; mState[i] = 0; }
  for (int i = mN - 1; i > 0; i--) { int j = (int)rnd(i + 1); int t = mCard[i]; mCard[i] = mCard[j]; mCard[j] = t; }
  mCursor = 0; mFirst = mSecond = -1; mMoves = 0; mPairs = 0; mPhase = 0;
}
void memFinish(bool quit) {
  int total = mN / 2;
  bool won = mPairs >= total;
  int score = won ? imax(1, 100 - mMoves) : 0;
  char b[80];
  if (won) snprintf(b, sizeof(b), "All %d pairs in %d moves!", total, mMoves); else snprintf(b, sizeof(b), "%d pairs found.", mPairs);
  gameEnd(won ? winTitle() : "Good try!", b, score, won ? 1 + total / 3 : mPairs / 3, 8 + mPairs * 2);
}
void memUpdate(uint32_t now) {
  uint32_t peek = isElder() ? 600 : 850;
  if (mPhase == 2) { if (now - mT > peek) { mState[mFirst] = 0; mState[mSecond] = 0; mCursor = mFirst; mFirst = mSecond = -1; mPhase = 0; } return; }
  if (mPhase == 3) { if (now - mT > 1200) memFinish(false); return; }
  if (evBc) { mCursor = mStep(mCursor, 1); PLAY(J_CLICK); }
  if (evBh) { mCursor = mStep(mCursor, -1); PLAY(J_CLICK); }
  if (evAc || evAh) {
    if (mState[mCursor] != 0) return;
    mState[mCursor] = 1;
    beep(1000, 40);
    if (mPhase == 0) { mFirst = mCursor; mPhase = 1; mCursor = mStep(mCursor, 1); }
    else {
      mSecond = mCursor; mMoves++;
      if (mCard[mFirst] == mCard[mSecond]) {
        mState[mFirst] = 2; mState[mSecond] = 2; mPairs++; PLAY(J_REWARD);
        mPhase = 0; mFirst = mSecond = -1;
        if (mPairs >= mN / 2) { mPhase = 3; mT = now; } else mCursor = mStep(mCursor, 1);
      } else { PLAY(J_NO); mPhase = 2; mT = now; }
    }
  }
}
void drawMemIcon(int id, int cx, int cy) {
  switch (id) {
    case 0: cv.fillEllipse(cx, cy + 3, 6, 7, C_NUT); cv.fillRoundRect(cx - 7, cy - 7, 14, 6, 3, C_CAP); break;
    case 1: cv.fillEllipse(cx, cy, 5, 9, C_LEAF1); cv.drawLine(cx, cy - 8, cx, cy + 10, C_TREE); break;
    case 2: cv.fillRect(cx - 2, cy + 1, 5, 8, C_BELLY); cv.fillEllipse(cx, cy - 1, 8, 6, C_RED); cv.fillCircle(cx - 3, cy - 3, 1, TFT_WHITE); break;
    case 3: drawBird(cx - 2, cy, 0, rgb(200, 200, 205), rgb(60, 60, 70)); cv.fillCircle(cx + 5, cy - 3, 2, TFT_BLACK); break;   // chickadee
    case 4: cv.fillCircle(cx - 5, cy - 6, 3, C_CHIP); cv.fillCircle(cx + 5, cy - 6, 3, C_CHIP); cv.fillCircle(cx, cy, 8, C_CHIP); cv.fillCircle(cx - 3, cy, 1, TFT_BLACK); cv.fillCircle(cx + 3, cy, 1, TFT_BLACK); break;
    case 5: cv.fillEllipse(cx, cy + 1, 5, 8, rgb(140, 95, 50)); for (int i = -5; i <= 5; i += 4) cv.drawLine(cx - 4, cy + i, cx + 4, cy + i - 3, C_CAPD); break;
    case 6: drawBird(cx - 2, cy, 0, C_JAY, rgb(40, 80, 170)); break;
    default: drawApache(cx - 4, cy - 2, 1, 0); break;
  }
}
void memDraw(uint32_t now) {
  bool w = isWideScreen();
  cv.fillScreen(C_MENU);
  int rows = mN / mCols;
  char b[48];
  snprintf(b, sizeof(b), "Pairs %d/%d  Moves %d", mPairs, mN / 2, mMoves);
  textC(b, 4, 1, C_CREAM);
  int cw, ch, pitch, vpitch, x0, y0;
  int availH = SCR_H - 30;
  pitch = (SCR_W - 8) / mCols; cw = imin(pitch - 4, 40);
  vpitch = imin(availH / rows, w ? 52 : 50); ch = vpitch - 4;
  x0 = (SCR_W - (mCols * pitch - 4)) / 2; y0 = 15 + (availH - rows * vpitch) / 2;
  for (int i = 0; i < mN; i++) {
    int x = x0 + (i % mCols) * pitch, y = y0 + (i / mCols) * vpitch;
    if (mState[i] == 0) {
      cv.fillRoundRect(x, y, cw, ch, 5, rgb(40, 110, 60));
      cv.drawRoundRect(x, y, cw, ch, 5, rgb(90, 170, 100));
      drawSmallAcorn(x + cw / 2, y + ch / 2, rgb(150, 215, 160));
    } else {
      cv.fillRoundRect(x, y, cw, ch, 5, C_CREAM);
      cv.drawRoundRect(x, y, cw, ch, 5, mState[i] == 2 ? TFT_GREEN : C_DIM);
      drawMemIcon(mCard[i], x + cw / 2, y + ch / 2);
    }
    if (i == mCursor && mPhase < 2) { cv.drawRoundRect(x - 2, y - 2, cw + 4, ch + 4, 6, TFT_YELLOW); cv.drawRoundRect(x - 1, y - 1, cw + 2, ch + 2, 5, TFT_YELLOW); }
  }
  if (mPhase == 3) textC("You win!", SCR_H - 11, 1, TFT_YELLOW);
  else gameHelp(DEV("\x1B\x1A move  Enter: flip", "SIDE next FRONT flip"));
}

// ============================================================ 2 OWL HIDE & SEEK
// The tree is two spots: bottom (behind the trunk) and top (in the leaves).
struct HSpot { int16_t x, y; uint8_t kind; uint8_t cover; };   // kind 0 tree-bottom 1 tree-top 2 log 3 bush 4 rock 5 hole
HSpot hs[6];
int hN = 2, hRound = 1, hWins = 0, hTries = 0, hMaxTries = 1, hHopN = 4, hTarget = 0, hCursor = 0, hGuess = 0, hState = 0;
int hHops[10];
uint32_t hT = 0;
bool hFound = false, hHoleCard = false;
int hideGY() { return isWideScreen() ? SCR_H - 22 : SCR_H - 60; }
void hideLayout() {
  bool w = isWideScreen();
  int gy = hideGY(), n = 0;
  int top = gy - 70;
  bool hole = isElder();
  auto add = [&](int x, int y, int k) { hs[n].x = x; hs[n].y = y; hs[n].kind = k; hs[n].cover = k; n++; };
  if (hN == 2) { add(w ? 70 : 38, gy, 0); add(w ? 170 : 100, gy, 3); }
  else if (hN == 3) { int tx = w ? 70 : 40; add(tx, gy, 0); add(tx, top, 1); add(w ? 170 : 100, gy, w ? 2 : 3); }
  else if (hN == 4) {
    if (w) { add(50, gy, 0); add(50, top, 1); add(125, gy, 2); add(195, gy, 3); }
    else { add(32, gy, 0); add(32, top, 1); add(103, gy, 0); add(103, top, 1); }
  } else {
    if (w) { add(42, gy, 0); add(42, top, 1); add(105, gy, 2); add(160, gy, 3); add(212, gy, hole ? 5 : 4); }
    else { add(26, gy, 0); add(26, top, 1); add(109, gy, 0); add(109, top, 1); add(67, gy, hole ? 5 : 4); }
  }
  hN = n;
}
void hideBeginRound(uint32_t now) {
  hHopN = imin(3 + hRound, 9);
  hHops[0] = (int)rnd(hN);
  for (int i = 1; i < hHopN; i++) { int x = (int)rnd(hN); while (x == hHops[i - 1]) x = (int)rnd(hN); hHops[i] = x; }
  hTarget = hHops[hHopN - 1];
  hTries = 0; hCursor = 0; hFound = false; hState = 3; hT = now;
}
void hideInit() {
  static const int tSP[5] = {2, 3, 4, 5, 5};
  int st = gStep();
  if (ageTier() == 0) st = (difficulty == 2) ? 1 : 0;
  hN = tSP[st];
  hMaxTries = hN == 2 ? 1 : hN == 5 ? 3 : 2;
  hideLayout();
  hRound = 1; hWins = 0; hHoleCard = false;
  hideBeginRound(nowMs());
}
int hopMs() { int base = ageTier() == 3 ? 420 : gStep() >= 3 ? 450 : 540; return base - hRound * 30; }
bool hideHint() { return ageTier() == 0 || (difficulty == 0 && hRound <= 2); }
void hideFinish() {
  char b[80]; snprintf(b, sizeof(b), "Found %d of 5!", hWins);
  gameEnd(hWins >= 3 ? winTitle() : "Good try!", b, hWins, hWins, 8 + hWins * 2);
}
void hideUpdate(uint32_t now) {
  if (hState == 3) { if (now - hT > 1000) { hState = 0; hT = now; } }
  else if (hState == 0) { if ((int)((now - hT) / hopMs()) >= hHopN - 1) { hState = 1; hT = now;
      if (hs[hTarget].kind == 5 && !pet.holeFound) { pet.holeFound = 1; hHoleCard = true; } } }
  else if (hState == 1) {
    if (evBc) { hCursor = (hCursor + 1) % hN; PLAY(J_CLICK); }
    if (evBh) { hCursor = (hCursor + hN - 1) % hN; PLAY(J_CLICK); }
    if (evAc || evAh) {
      hGuess = hCursor;
      if (hGuess == hTarget) { hFound = true; hWins++; PLAY(J_WIN); if (hs[hTarget].kind == 5) jAdd(J_HOLE); }
      else { hTries++; PLAY(J_NO); }
      hState = 2; hT = now;
    }
  } else if (hState == 2) {
    if (now - hT > 1300) {
      if (hFound || hTries >= hMaxTries) {
        if (hRound >= 5) { hideFinish(); if (hHoleCard) queueCard("Whoa!", "A secret hiding spot! $ found the old squirrel hole.", "", 2, 0); return; }
        hRound++; hideBeginRound(now);
      } else { hState = 1; hT = now; }
    }
  }
}
void drawHideCover(int i, int shake) {
  const HSpot& s = hs[i];
  int x = s.x + shake, gy = s.y;
  uint16_t out = rgb(70, 35, 15);
  switch (s.kind) {
    case 0: {                                           // the whole tree (drawn once, with the bottom spot)
      int g = hideGY();
      cv.fillRoundRect(x - 13, g - 92, 26, 94, 5, out);
      cv.fillRoundRect(x - 12, g - 91, 24, 92, 4, C_TRUNK);
      cv.drawFastVLine(x - 6, g - 80, 60, C_TRUNKD);
      cv.fillCircle(x - 16, g - 84, 16, leafCol(C_TREE, 1)); cv.fillCircle(x + 16, g - 84, 16, leafCol(C_TREE, 2));
      cv.fillCircle(x, g - 98, 18, leafCol(C_TREE2, 3));
      break;
    }
    case 1: break;
    case 2: cv.fillRoundRect(x - 27, gy - 29, 54, 31, 12, out); cv.fillRoundRect(x - 26, gy - 28, 52, 29, 11, C_TRUNK);
            cv.drawFastHLine(x - 18, gy - 20, 30, C_TRUNKD); cv.fillEllipse(x + 19, gy - 13, 7, 12, C_NUTL); break;
    case 3: cv.fillCircle(x - 14, gy - 12, 13, C_TREE); cv.fillCircle(x + 14, gy - 12, 13, C_TREE); cv.fillCircle(x, gy - 20, 16, C_TREE2);
            cv.fillCircle(x - 10, gy - 10, 2, C_RED); cv.fillCircle(x + 8, gy - 15, 2, C_RED); break;
    case 4: cv.fillEllipse(x, gy - 12, 20, 14, rgb(95, 95, 100)); cv.fillEllipse(x - 2, gy - 14, 17, 11, C_ROCK); break;
    case 5: cv.fillEllipse(x + 12, gy - 3, 8, 4, C_TRAILD); cv.fillEllipse(x, gy - 2, 10, 5, rgb(20, 12, 6)); break;
  }
}
int hideTailX(int i) { const HSpot& s = hs[i]; return s.kind <= 1 ? s.x + 14 : s.kind == 2 ? s.x + 26 : s.kind == 3 ? s.x + 28 : s.x + 22; }
void hideDraw(uint32_t now) {
  useSnapshot();
  bool w = isWideScreen();
  int gy = hideGY();
  setScene(0, gy, SCR_H);
  drawPlace(2, 0, now);
  drawOwl(SCR_W - 16, 26, now);                          // the barred owl watches
  setFur(fur);
  if (hState == 1 && hideHint() && hs[hTarget].kind != 5 && (hRound == 1 || ageTier() == 0 || ((now / 500) % 2))) {
    int tx = hideTailX(hTarget), ty = hs[hTarget].y - 12 + (int)(sinf(now * 0.01f) * 2);
    cv.fillCircle(tx, ty, 6, F_OUT); cv.fillCircle(tx, ty, 5, F_TAIL);
  }
  for (int i = 0; i < hN; i++) {
    int shk = (hState == 2 && !hFound && i == hGuess) ? (int)(sinf((now - hT) * 0.06f) * 3) : 0;
    drawHideCover(i, shk);
  }
  const char* cap = "Pick a hiding spot";
  if (hState == 3 || hState == 0) {
    int x0, y0, x1, y1; float f = 0;
    if (hState == 3) { x0 = x1 = hs[hHops[0]].x; y0 = y1 = hs[hHops[0]].y; }
    else {
      int ms = hopMs(), idx = imin((int)((now - hT) / ms), hHopN - 2);
      f = clampf((float)((now - hT) - idx * ms) / (float)ms, 0, 1);
      x0 = hs[hHops[idx]].x; y0 = hs[hHops[idx]].y; x1 = hs[hHops[idx + 1]].x; y1 = hs[hHops[idx + 1]].y;
    }
    int x = x0 + (int)((x1 - x0) * f), y = y0 + (int)((y1 - y0) * f);
    drawSquirrel(1, x, y, now, 3, 0, (x0 != x1) ? (int)(sinf(f * 3.1416f) * 22) : 0, 0);
    cap = "Watch closely!";
  } else if (hState == 2) {
    if (hFound || hTries >= hMaxTries) {
      int up = (int)(sinf(imin((int)(now - hT), 400) * 0.00785f) * 14);
      drawSquirrel(1, hs[hTarget].x, hs[hTarget].y, now, 4, 0, 26 + up, 0);
      cap = hFound ? "Found!" : "Over here!";
    } else cap = "Not here! Try again";
  } else {
    // every hiding spot gets the same yellow box, fitted to its shape
    const HSpot& s = hs[hCursor];
    static const int8_t BOX[6][4] = {{-16, -36, 32, 38}, {-20, -46, 40, 34}, {-29, -31, 58, 34},
                                     {-30, -38, 60, 40}, {-22, -28, 44, 30}, {-15, -9, 32, 13}};
    const int8_t* bx = BOX[s.kind];
    int pulse = (now / 250) % 2;
    cv.drawRoundRect(s.x + bx[0] - pulse, s.y + bx[1] - pulse, bx[2] + pulse * 2, bx[3] + pulse * 2, 6, TFT_YELLOW);
    cv.drawRoundRect(s.x + bx[0] + 1 - pulse, s.y + bx[1] + 1 - pulse, bx[2] - 2 + pulse * 2, bx[3] - 2 + pulse * 2, 5, TFT_YELLOW);
  }
  char b[40]; snprintf(b, sizeof(b), "Round %d/5  Found %d", hRound, hWins);
  cv.fillRect(0, 0, SCR_W, 12, C_MENU);
  textAt(b, 3, 2, 1, C_CREAM);
  if (w) textR(cap, SCR_W - 3, 2, 1, C_ORANGE); else textC(cap, 14, 1, C_DARK);
  gameHelp(DEV("\x1B\x1A move  Enter: pick", "SIDE next FRONT pick"));
}

// ============================================================ GAMES: LUCK & BOARD
// A simple pick list used by the coin and dice boards.
void drawPickRow(const char* label, const char* pay, int x, int y, int w, bool sel) {
  cv.fillRoundRect(x, y, w, 12, 3, sel ? C_MENUHI : rgb(30, 60, 45));
  if (sel) cv.drawRoundRect(x, y, w, 12, 3, TFT_YELLOW);
  textAt(label, x + 4, y + 2, 1, C_CREAM);
  textR(pay, x + w - 4, y + 2, 1, C_GOLD);
}
int boardLevel() { int b = ageTier() == 0 ? 0 : ageTier() == 1 ? 1 : 2; return clampi(b + difficulty - 1, 0, 2); }

void drawCoin(int x, int y, int face, bool gold, float squash) {
  int rx = imax(1, (int)(10 * fabsf(squash)));
  uint16_t rim = gold ? rgb(180, 130, 20) : rgb(120, 120, 130), body = gold ? C_GOLD : rgb(200, 200, 210);
  cv.fillEllipse(x, y, rx + 1, 11, rim);
  cv.fillEllipse(x, y, rx, 10, body);
  if (rx < 6) return;
  if (face == 1) { cv.fillCircle(x - 4, y - 5, 2, rim); cv.fillCircle(x + 4, y - 5, 2, rim); cv.fillCircle(x, y, 5, rim); cv.fillCircle(x - 2, y - 1, 1, body); cv.fillCircle(x + 2, y - 1, 1, body); }
  else { cv.fillEllipse(x, y + 2, 4, 5, rim); cv.fillRoundRect(x - 5, y - 5, 10, 4, 2, rim); }
}
void drawDie(int x, int y, int v, int s) {
  cv.fillRoundRect(x - s, y - s, s * 2, s * 2, 4, TFT_WHITE);
  cv.drawRoundRect(x - s, y - s, s * 2, s * 2, 4, C_DARK);
  int o = s / 2, r = imax(1, s / 5);
  bool p[7] = {false};
  // 0 center, 1 TL, 2 TR, 3 ML, 4 MR, 5 BL, 6 BR
  if (v % 2) p[0] = true;
  if (v >= 2) { p[1] = true; p[6] = true; }
  if (v >= 4) { p[2] = true; p[5] = true; }
  if (v == 6) { p[3] = true; p[4] = true; }
  static const int8_t tDX[7] = {0, -1, 1, -1, 1, -1, 1}, tDY[7] = {0, -1, -1, 0, 0, 1, 1};
  for (int i = 0; i < 7; i++) if (p[i]) cv.fillCircle(x + tDX[i] * o, y + tDY[i] * o, r, C_DARK);
}
// ============================================================ 3 OTTER: TWO COINS (Dec 13: the small version of his coin board)
// 5 flips. Guess before each flip: BOTH HEADS, BOTH TAILS, or ONE OF EACH. Both = 3 nuts, one of each = 1 nut.
// A wrong guess just scores nothing that round. Rare: a golden coin doubles it, a coin on its edge.
int coSel = 0, coPhase = 0, coRound = 1, coPot = 0, coGold = -1, coEdge = -1, coRes[2] = {0, 0}, coGot = 0;
bool coFumble = false, coWin = false;
uint32_t coT = 0;
const int CO_ROUNDS = 5;
const char* const CO_PICK[3] = {"BOTH HEADS", "BOTH TAILS", "ONE OF EACH"};
const uint8_t CO_PAY[3] = {3, 3, 1};
bool coWins(int sel) { int h = coRes[0] + coRes[1]; return sel == 0 ? h == 2 : sel == 1 ? h == 0 : h == 1; }
void coinsInit() { coSel = 0; coPhase = 0; coRound = 1; coPot = 0; coT = nowMs(); }
void coinsUpdate(uint32_t now) {
  uint32_t t = since(now, coT);
  if (coPhase == 0) {
    if (evBc || evRight || evDown) { coSel = (coSel + 1) % 3; PLAY(J_CLICK); }
    if (evBh || evLeft || evUp) { coSel = (coSel + 2) % 3; PLAY(J_CLICK); }
    if (evAc || evAh) {
      coGold = rnd(15) == 0 ? (int)rnd(2) : -1; coEdge = rnd(100) == 0 ? (int)rnd(2) : -1;
      coRes[0] = (int)rnd(2); coRes[1] = (int)rnd(2); coFumble = false;
      coPhase = 1; coT = now; beep(1500, 30);
    }
  } else if (coPhase == 1) {
    if (t > 1300) {
      coGot = 0;
      if (coEdge >= 0) { jAdd(J_EDGECOIN); coGot = 3; coWin = true; PLAY(J_GOLD); }
      else {
        coWin = coWins(coSel);
        if (!coWin && babyAlwaysWins()) {                 // the otter fumbles it... the right way up
          if (coSel == 0) { coRes[0] = coRes[1] = 1; } else if (coSel == 1) { coRes[0] = coRes[1] = 0; } else { coRes[0] = 1; coRes[1] = 0; }
          coWin = true; coFumble = true;
        }
        if (coWin) { coGot = CO_PAY[coSel] * (coGold >= 0 ? 2 : 1); if (coGold >= 0) { jAdd(J_GOLDCOIN); PLAY(J_GOLD); } else PLAY(J_REWARD); }
        else PLAY(J_NO);
      }
      coPot += coGot;
      coPhase = 2; coT = now;
    }
  } else if (coPhase == 2) {
    if (t > 1500 || ((evAc || evAh) && t > 400)) {
      if (coRound >= CO_ROUNDS) {
        char b[60]; snprintf(b, sizeof(b), "Five flips! You won %d nut%s.", coPot, coPot == 1 ? "" : "s");
        gameEnd(coPot >= 6 ? winTitle() : "Good flipping!", b, coPot, coPot, 6 + imin(coPot, 10)); return;
      }
      coRound++; coPhase = 0;
    }
  }
}
void coinsDraw(uint32_t now) {
  bool w = isWideScreen();
  cv.fillScreen(C_MENU);
  cv.fillRect(0, 0, SCR_W, 12, rgb(20, 30, 25));
  char b[40]; snprintf(b, sizeof(b), "Flip %d of %d", coRound, CO_ROUNDS); textAt(b, 3, 2, 1, C_CREAM);
  snprintf(b, sizeof(b), "Nuts %d", coPot); textR(b, SCR_W - 3, 2, 1, C_GOLD);
  int cy = w ? 36 : 52, cx1 = SCR_W / 2 - 22, cx2 = SCR_W / 2 + 22;
  uint32_t t = since(now, coT);
  for (int i = 0; i < 2; i++) {
    int cx = i ? cx2 : cx1;
    if (coPhase == 1) { float sq = cosf(t * 0.025f + i); drawCoin(cx, cy - (int)(sinf(t * 0.0024f) * 10), (t / 80 + i) % 2, false, sq); }
    else if (coPhase == 2) drawCoin(cx, cy, coRes[i], coGold == i, (coEdge == i) ? 0.15f : 1.0f);
    else drawCoin(cx, cy, i, false, 1.0f);
  }
  if (coPhase == 2) {
    const char* m = coEdge >= 0 ? "On its EDGE! +3" : coFumble ? "The otter fumbled!" : coWin ? "Right!" : "Nope!";
    textC(m, cy + 18, 1, coWin ? TFT_GREEN : C_RED);
    if (coGot > 0) { snprintf(b, sizeof(b), "+%d nut%s", coGot, coGot == 1 ? "" : "s"); textC(b, cy + 30, 1, C_GOLD); }
  } else textC(coPhase == 1 ? "Flipping..." : "Heads or tails?", cy + 18, 1, C_DIM);
  int bw = w ? 150 : SCR_W - 16, bx = (SCR_W - bw) / 2, by = w ? 82 : 100;
  for (int i = 0; i < 3; i++) {
    char pay[8]; snprintf(pay, sizeof(pay), "+%d", CO_PAY[i]);
    drawPickRow(CO_PICK[i], pay, bx, by + i * (w ? 13 : 22), bw, coPhase == 0 && coSel == i);
    if (coPhase != 0 && coSel == i) cv.drawRoundRect(bx, by + i * (w ? 13 : 22), bw, 12, 3, C_GOLD);
  }
  gameHelp(DEV("\x18\x19 pick  Enter: flip", "SIDE pick FRONT flip"));
}

// ============================================================ 4 PORCUPINE: ONE DIE (Dec 13: the small version of his dice board)
// 5 rolls. Each roll asks one question: EVEN or ODD, or HIGH (4-6) or LOW (1-3). Right = 1 nut.
// Rare: a golden die doubles it.
int dkSel = 0, dkPhase = 0, dkRoll = 1, dkPot = 0, dkD = 1, dkQ = 0, dkGot = 0;
bool dkWin = false, dkGold = false, dkFumble = false;
uint32_t dkT = 0;
const int DK_ROUNDS = 5;
bool dkWins(int q, int sel, int v) { return q == 0 ? (sel == 0) == (v % 2 == 0) : (sel == 0) == (v >= 4); }
void diceInit() { dkSel = 0; dkPhase = 0; dkRoll = 1; dkPot = 0; dkQ = (int)rnd(2); dkT = nowMs(); }
void diceUpdate(uint32_t now) {
  uint32_t t = since(now, dkT);
  if (dkPhase == 0) {
    if (evBc || evBh || evLeft || evRight || evUp || evDown) { dkSel = 1 - dkSel; PLAY(J_CLICK); }
    if (evAc || evAh) { dkD = 1 + (int)rnd(6); dkGold = rnd(15) == 0; dkFumble = false; dkPhase = 1; dkT = now; beep(1200, 30); }
  } else if (dkPhase == 1) {
    if (t > 1200) {
      dkWin = dkWins(dkQ, dkSel, dkD);
      if (!dkWin && babyAlwaysWins()) {                    // the porcupine bumps the table... the right way
        for (int v = 1; v <= 6; v++) if (dkWins(dkQ, dkSel, v)) { dkD = v; break; }
        dkWin = true; dkFumble = true;
      }
      dkGot = dkWin ? (dkGold ? 2 : 1) : 0;
      if (dkWin && dkGold) { jAdd(J_DICEGOLD); PLAY(J_GOLD); } else if (dkWin) PLAY(J_REWARD); else PLAY(J_NO);
      dkPot += dkGot; dkPhase = 2; dkT = now;
    }
  } else if (dkPhase == 2) {
    if (t > 1500 || ((evAc || evAh) && t > 400)) {
      if (dkRoll >= DK_ROUNDS) {
        char b[60]; snprintf(b, sizeof(b), "Five rolls! You won %d nut%s.", dkPot, dkPot == 1 ? "" : "s");
        gameEnd(dkPot >= 4 ? winTitle() : "Good rolling!", b, dkPot, dkPot, 6 + imin(dkPot * 2, 10)); return;
      }
      dkRoll++; dkPhase = 0; dkSel = 0; dkQ = (int)rnd(2);
    }
  }
}
void diceDraw(uint32_t now) {
  bool w = isWideScreen();
  cv.fillScreen(C_MENU);
  cv.fillRect(0, 0, SCR_W, 12, rgb(20, 30, 25));
  char b[40]; snprintf(b, sizeof(b), "Roll %d of %d", dkRoll, DK_ROUNDS); textAt(b, 3, 2, 1, C_CREAM);
  snprintf(b, sizeof(b), "Nuts %d", dkPot); textR(b, SCR_W - 3, 2, 1, C_GOLD);
  int dy = w ? 42 : 56, s = w ? 14 : 18;
  uint32_t t = since(now, dkT);
  int v = dkPhase == 1 ? 1 + (int)((t / 90) % 6) : dkPhase == 2 ? dkD : 5;
  if (dkPhase == 2 && dkGold) cv.fillRoundRect(SCR_W / 2 - s - 3, dy - s - 3, s * 2 + 6, s * 2 + 6, 6, C_GOLD);
  drawDie(SCR_W / 2, dy - (dkPhase == 1 ? (int)(fabsf(sinf(t * 0.01f)) * 8) : 0), v, s);
  static const char* const tQ[2] = {"EVEN or ODD?", "HIGH or LOW?"};
  static const char* const tA[2][2] = {{"EVEN 2 4 6", "ODD 1 3 5"}, {"HIGH 4 5 6", "LOW 1 2 3"}};
  int ty = dy + s + 6;
  if (dkPhase == 2) {
    textC(dkFumble ? "Porcupine bump!" : dkWin ? "Right!" : "Nope!", ty, 1, dkWin ? TFT_GREEN : C_RED);
    if (dkGot > 0) { snprintf(b, sizeof(b), "+%d nut%s", dkGot, dkGot == 1 ? "" : "s"); textC(b, ty + 12, 1, C_GOLD); }
  } else textC(dkPhase == 1 ? "Rolling..." : tQ[dkQ], ty, 1, C_CREAM);
  int bw = w ? 104 : SCR_W - 16, bx0 = w ? SCR_W / 2 - bw - 4 : 8, by = w ? 98 : ty + 34;
  for (int i = 0; i < 2; i++) {
    int bx = w ? bx0 + i * (bw + 8) : bx0, yy = w ? by : by + i * 22;
    drawPickRow(tA[dkQ][i], "+1", bx, yy, bw, dkPhase == 0 && dkSel == i);
    if (dkPhase != 0 && dkSel == i) cv.drawRoundRect(bx, yy, bw, 12, 3, C_GOLD);
  }
  gameHelp(DEV("\x1B\x1A pick  Enter: roll", "SIDE pick FRONT roll"));
}

#if 0   // ---- the big Heads or Tails and High & Low boards (Version 1.0), parked for a future version
// ============================================================ 3 OTTER HEADS OR TAILS
int coBoard = 0, coSel = 0, coPhase = 0, coRound = 1, coPot = 0, coN = 1, coGold = -1, coEdge = -1, coHeads = 0;
bool coFumble = false, coWin = false, coTake = false;
int coRes[4];
uint32_t coT = 0;
const char* const CO_NAMES[3][6] = {
  {"Heads", "Tails", "", "", "", ""},
  {"Heads", "Tails", "Any triple", "Triple heads", "Triple tails", ""},
  {"Heads", "Even", "Tails", "Any 4 same", "4 heads", "4 tails"}};
const uint8_t CO_PAY[3][6] = {{1, 1, 0, 0, 0, 0}, {1, 1, 3, 6, 6, 0}, {1, 1, 1, 6, 12, 12}};
const uint8_t CO_NB[3] = {2, 5, 6};
const uint8_t CO_NC[3] = {1, 3, 4};
bool coWinsBig(int b, int bet, int h) {
  int n = CO_NC[b];
  if (b == 0) return bet == 0 ? h == 1 : h == 0;
  if (b == 1) { switch (bet) { case 0: return h >= 2; case 1: return h <= 1; case 2: return h == 0 || h == 3; case 3: return h == 3; default: return h == 0; } }
  switch (bet) { case 0: return h >= 3; case 1: return h == 2; case 2: return h <= 1; case 3: return h == 0 || h == n; case 4: return h == n; default: return h == 0; }
}
void coinsInitBig() {
  coBoard = boardLevel(); coN = CO_NC[coBoard];
  coSel = 0; coPhase = 0; coRound = 1; coPot = 0; coT = nowMs();
}
void coFlipBig(uint32_t now) {
  coHeads = 0; coGold = (rnd(15) == 0) ? (int)rnd(coN) : -1; coEdge = (rnd(100) == 0) ? (int)rnd(coN) : -1;
  for (int i = 0; i < coN; i++) { coRes[i] = (int)rnd(2); coHeads += coRes[i]; }
  coFumble = false;
  coPhase = 1; coT = now; beep(1500, 30);
}
void coinsUpdateBig(uint32_t now) {
  uint32_t t = since(now, coT);
  if (coPhase == 0) {
    if (evBc) { coSel = (coSel + 1) % CO_NB[coBoard]; PLAY(J_CLICK); }
    if (evBh) { coSel = (coSel + CO_NB[coBoard] - 1) % CO_NB[coBoard]; PLAY(J_CLICK); }
    if (evAc || evAh) coFlipBig(now);
  } else if (coPhase == 1) {
    if (t > 1300) {
      if (coEdge >= 0) { jAdd(J_EDGECOIN); coPot += 3; coWin = true; PLAY(J_GOLD); }
      else {
        coWin = coWinsBig(coBoard, coSel, coHeads);
        if (!coWin && babyAlwaysWins() && coBoard == 0) {     // the otter fumbles it... the right way up
          coRes[0] = 1 - coRes[0]; coHeads = coRes[0]; coWin = true; coFumble = true;
        }
        if (coWin) {
          int pay = CO_PAY[coBoard][coSel] * (coGold >= 0 ? 2 : 1);
          coPot += pay;
          if (coGold >= 0) { jAdd(J_GOLDCOIN); PLAY(J_GOLD); } else PLAY(J_REWARD);
        } else PLAY(J_NO);
      }
      coPhase = 2; coT = now; coTake = false;
    }
  } else if (coPhase == 2) {
    if (t > 1500) {
      if (!coWin) { coPot /= 2; char b[60]; snprintf(b, sizeof(b), "Wrong call! You keep half: %d.", coPot); gameEnd("Good try!", b, coPot, coPot, 6 + coPot); return; }
      if (coRound >= 5) { char b[60]; snprintf(b, sizeof(b), "Five in a row! Pot: %d.", coPot); gameEnd(winTitle(), b, coPot, coPot, 8 + coPot); return; }
      coPhase = 3; coT = now;
    }
  } else if (coPhase == 3) {
    if (evBc || evBh) { coTake = !coTake; PLAY(J_CLICK); }
    if (evAc || evAh) {
      if (coTake) { char b[60]; snprintf(b, sizeof(b), "You took the pot: %d.", coPot); gameEnd(winTitle(), b, coPot, coPot, 8 + coPot); return; }
      coRound++; coPhase = 0; PLAY(J_PICK);
    }
  }
}
void coinsDrawBig(uint32_t now) {
  useSnapshot();
  bool w = isWideScreen();
  int gy = SCR_H - 14;
  setScene(0, gy, SCR_H);
  drawPlace(0, 0, now);
  // the otter on the bank
  int ox = w ? SCR_W - 18 : SCR_W - 20, oy = w ? 26 : 50;
  cv.fillEllipse(ox, oy + 8, 9, 12, rgb(110, 75, 45)); cv.fillCircle(ox, oy - 6, 7, rgb(110, 75, 45));
  cv.fillCircle(ox, oy - 4, 4, rgb(200, 170, 130)); cv.fillCircle(ox - 3, oy - 8, 1, TFT_BLACK); cv.fillCircle(ox + 3, oy - 8, 1, TFT_BLACK);
  char b[48];
  cv.fillRect(0, 0, SCR_W, 12, C_MENU);
  snprintf(b, sizeof(b), "Flip %d/5  Pot %d", coRound, coPot);
  textAt(b, 3, 2, 1, C_CREAM);
  int cy = w ? 34 : 40;
  int sp = 26, cx0 = (w ? SCR_W / 2 - 20 : SCR_W / 2) - (coN - 1) * sp / 2;
  for (int i = 0; i < coN; i++) {
    int x = cx0 + i * sp;
    if (coPhase == 1) {
      float tt = since(now, coT) / 1000.0f;
      int up = (int)(sinf(clampf(tt / 1.3f, 0, 1) * 3.1416f) * 18);
      drawCoin(x, cy - up, (int)(tt * 12 + i) % 2, i == coGold, cosf(tt * 20 + i));
    } else if (coPhase >= 2 || coRound > 1) {
      if (coPhase >= 2 && i == coEdge) { cv.fillRect(x - 1, cy - 10, 3, 20, C_GOLD); cv.drawRect(x - 2, cy - 11, 5, 22, rgb(180, 130, 20)); }
      else if (coPhase >= 2) drawCoin(x, cy, coRes[i], i == coGold, 1);
      else drawCoin(x, cy, 1, false, 1);
    } else drawCoin(x, cy, 1, false, 1);
  }
  int ly = w ? 52 : 62, lx = w ? 8 : 6, lw = w ? SCR_W - 16 : SCR_W - 12;
  if (coPhase == 0) {
    int n = CO_NB[coBoard];
    if (w && n > 3) {                                    // two columns
      int colW = (lw - 6) / 2;
      for (int i = 0; i < n; i++) { char p[8]; snprintf(p, sizeof(p), "x%d", CO_PAY[coBoard][i]); drawPickRow(CO_NAMES[coBoard][i], p, lx + (i / 3) * (colW + 6), ly + (i % 3) * 14, colW, i == coSel); }
    } else for (int i = 0; i < n; i++) { char p[8]; snprintf(p, sizeof(p), "x%d", CO_PAY[coBoard][i]); drawPickRow(CO_NAMES[coBoard][i], p, lx, ly + i * 14, lw, i == coSel); }
    gameHelp(DEV("\x1B\x1A bet  Enter: flip", "SIDE bet FRONT flip"));
  } else if (coPhase == 1) textC("Flip!", ly + 4, 2, C_DARK);
  else if (coPhase == 2) {
    const char* m = coEdge >= 0 ? "On its EDGE! +3" : coFumble ? "The otter fumbled it!" : coWin ? (coGold >= 0 ? "Golden coin! x2!" : "You called it!") : "Wrong call!";
    drawWrap(m, SCR_W / 2, ly + 2, 1, coWin ? C_DARK : C_RED, SCR_W - 10);
    if (coFumble) drawWrap("Lucky you!", SCR_W / 2, ly + 16, 1, C_DARK, SCR_W - 10);
  } else {
    drawWrap("Keep going or take the pot? Wrong = keep half.", SCR_W / 2, ly - 2, 1, C_DARK, SCR_W - 10);
    int by = ly + (w ? 22 : 30), bw = w ? 90 : 60;
    for (int i = 0; i < 2; i++) {
      int bx = SCR_W / 2 - bw - 4 + i * (bw + 8);
      bool s = (coTake ? 1 : 0) == i;
      cv.fillRoundRect(bx, by, bw, 16, 4, s ? C_MENUHI : C_MENU);
      if (s) cv.drawRoundRect(bx, by, bw, 16, 4, TFT_YELLOW);
      textCX(i ? (w ? "Take the pot" : "Take") : (w ? "Keep going" : "Keep"), bx + bw / 2, by + 4, 1, C_CREAM);
    }
    gameHelp(DEV("\x1B\x1A switch  Enter: ok", "SIDE switch FRONT ok"));
  }
}

// ============================================================ 4 PORCUPINE HIGH & LOW
// Board: top row 2..6, middle Even / Low / 7 / High / Odd, bottom row 8..12.
int dkBoard = 0, dkSel = 0, dkPhase = 0, dkRoll = 1, dkPot = 0, dkD1 = 1, dkD2 = 1;
bool dkWin = false, dkBump = false, dkGold = false;
uint32_t dkT = 0;
int dkCells[15], dkN = 0;
int dkPayBig(int cell) {
  if (cell >= 5 && cell <= 9) { int m = cell - 5; return m == 2 ? 5 : 1; }
  int n = cell < 5 ? cell + 2 : cell - 2;              // top 2..6, bottom 8..12
  static const int tP[13] = {0, 0, 30, 15, 10, 7, 6, 5, 6, 7, 10, 15, 30};
  return tP[n];
}
const char* dkLabel(int cell, char* b) {
  if (cell >= 5 && cell <= 9) { static const char* const tM[5] = {"E", "L", "7", "H", "O"}; return tM[cell - 5]; }
  snprintf(b, 4, "%d", cell < 5 ? cell + 2 : cell - 2); return b;
}
const char* dkName(int cell, char* b) {
  if (dkBoard == 0) return cell == 5 ? "Even" : "Odd";
  if (cell >= 5 && cell <= 9) { static const char* const tM[5] = {"Even", "Low (2-6)", "Seven", "High (8-12)", "Odd"}; return tM[cell - 5]; }
  snprintf(b, 16, "Exactly %d", cell < 5 ? cell + 2 : cell - 2); return b;
}
bool dkWinsBig(int cell, int sum) {
  if (cell == 5) return sum % 2 == 0;
  if (cell == 9) return sum % 2 == 1;
  if (cell == 6) return sum >= 2 && sum <= 6;
  if (cell == 8) return sum >= 8;
  if (cell == 7) return sum == 7;
  return sum == (cell < 5 ? cell + 2 : cell - 2);
}
void diceInitBig() {
  dkBoard = boardLevel();
  dkN = 0;
  if (dkBoard == 0) { dkCells[dkN++] = 5; dkCells[dkN++] = 9; }
  else if (dkBoard == 1) for (int c = 5; c <= 9; c++) dkCells[dkN++] = c;
  else for (int c = 0; c < 15; c++) dkCells[dkN++] = c;
  dkSel = dkBoard == 2 ? 5 : 0; dkPhase = 0; dkRoll = 1; dkPot = 0; dkT = nowMs();
}
void diceUpdateBig(uint32_t now) {
  uint32_t t = since(now, dkT);
  if (dkPhase == 0) {
    if (evBc) { dkSel = (dkSel + 1) % dkN; PLAY(J_CLICK); }
    if (evBh) { dkSel = (dkSel + dkN - 1) % dkN; PLAY(J_CLICK); }
    if (evAc || evAh) { dkPhase = 1; dkT = now; dkD1 = 1 + (int)rnd(6); dkD2 = dkBoard == 0 ? 0 : 1 + (int)rnd(6); dkBump = false; dkGold = false; }
  } else if (dkPhase == 1) {
    if (t > 1100) {
      int cell = dkCells[dkSel];
      int sum = dkD1 + dkD2;
      dkWin = dkWinsBig(cell, sum);
      if (!dkWin && babyAlwaysWins() && dkBoard == 0) {        // a little animal bumps the die over
        dkD1 = dkD1 == 6 ? 5 : dkD1 + 1; dkBump = true; dkWin = true;
      }
      if (dkBoard > 0 && (sum == 2 || sum == 12)) { dkGold = true; gGolden = true; jAdd(J_DICEGOLD); dkPot += 99; PLAY(J_GOLD); }
      if (dkWin) { dkPot += dkPayBig(cell); if (!dkGold) PLAY(J_REWARD); } else if (!dkGold) PLAY(J_NO);
      dkPhase = 2; dkT = now;
    }
  } else if (dkPhase == 2) {
    if (t > 1700) {
      if (dkRoll >= 5) {
        char b[70];
        if (dkGold || dkPot >= 99) snprintf(b, sizeof(b), "The Golden Acorn trophy! Full pockets!");
        else snprintf(b, sizeof(b), "Five rolls done. You won %d.", dkPot);
        int nutsW = dkPot >= 99 ? 99 : (dkPot + 1) / 2;
        gameEnd(dkPot > 0 ? winTitle() : "Good try!", b, imin(dkPot, 999), nutsW, 6 + imin(dkPot, 12));
        return;
      }
      dkRoll++; dkPhase = 0;
    }
  }
}
void diceDrawBig(uint32_t now) {
  bool w = isWideScreen();
  cv.fillScreen(rgb(30, 80, 50));                       // the felt is a mossy log top
  cv.fillRect(0, 0, SCR_W, 12, C_MENU);
  char b[48];
  snprintf(b, sizeof(b), "Roll %d/5  Won %d", dkRoll, dkPot >= 99 ? 99 : dkPot);
  textAt(b, 3, 2, 1, C_CREAM);
  // dice
  int dy = w ? 30 : 34;
  int dx = w ? SCR_W - 50 : SCR_W / 2;
  bool rolling = dkPhase == 1;
  int v1 = rolling ? 1 + (int)((now / 70) % 6) : dkD1, v2 = rolling ? 1 + (int)((now / 90 + 3) % 6) : dkD2;
  if (dkBoard == 0) drawDie(dx, dy, v1, 11);
  else { drawDie(dx - 14, dy, v1, 11); drawDie(dx + 14, dy, v2, 11); }
  // the board
  int gx, gy0, cw, ch;
  if (w) { gx = 8; gy0 = 18; cw = 26; ch = 22; } else { gx = 4; gy0 = 54; cw = 25; ch = 20; }
  if (dkBoard == 0) {
    for (int i = 0; i < 2; i++) {
      int bw = w ? 70 : 56, bx = (w ? 10 : SCR_W / 2 - bw - 3) + i * (bw + 6), by = w ? 30 : 60;
      bool sel = dkSel == i;
      cv.fillRoundRect(bx, by, bw, 34, 5, sel ? C_MENUHI : C_MENU);
      if (sel) cv.drawRoundRect(bx, by, bw, 34, 5, TFT_YELLOW);
      textCX(i ? "ODD" : "EVEN", bx + bw / 2, by + 8, 1, C_CREAM);
      textCX("x1", bx + bw / 2, by + 20, 1, C_GOLD);
    }
  } else {
    for (int k = 0; k < dkN; k++) {
      int cell = dkCells[k];
      int row = dkBoard == 1 ? 0 : cell / 5, col = cell % 5;
      int x = gx + col * (cw + 2), y = gy0 + row * (ch + 2) + (dkBoard == 1 ? ch : 0);
      bool sel = k == dkSel;
      cv.fillRoundRect(x, y, cw, ch, 3, row == 1 || dkBoard == 1 ? rgb(60, 45, 30) : C_MENU);
      if (sel) { cv.drawRoundRect(x - 1, y - 1, cw + 2, ch + 2, 4, TFT_YELLOW); cv.drawRoundRect(x, y, cw, ch, 3, TFT_YELLOW); }
      char lb[4];
      textCX(dkLabel(cell, lb), x + cw / 2, y + 3, 1, C_CREAM);
      char p[6]; snprintf(p, sizeof(p), "%d", dkPayBig(cell));
      textCX(p, x + cw / 2, y + ch - 10, 1, C_GOLD);
    }
  }
  int my = w ? 92 : 128;
  char nb[20];
  if (dkPhase == 0) {
    snprintf(b, sizeof(b), "%s: x%d", dkName(dkCells[dkSel], nb), dkPayBig(dkCells[dkSel]));
    textC(b, my, 1, C_CREAM);
    gameHelp(DEV("\x1B\x1A pick  Enter: roll", "SIDE pick FRONT roll"));
  } else if (dkPhase == 1) textC("Rolling...", my, 1, C_CREAM);
  else {
    if (dkBoard > 0) { snprintf(b, sizeof(b), "Rolled %d", dkD1 + dkD2); textC(b, my, 1, C_CREAM); }
    const char* m = dkGold ? "GOLDEN ACORN!" : dkBump ? "A chipmunk bumped it!" : dkWin ? "Winner!" : "Not this time";
    textC(m, my + 12, 1, dkGold ? C_GOLD : dkWin ? TFT_GREEN : C_ORANGE);
    if (dkGold) drawGoldShine(SCR_W / 2, my + 30, now);
  }
}

#endif

// ============================================================ 7 PORCUPINE TRAIL RACE
int trLen = 12, trMe = 0, trPorc = 0, trPhase = 0, trDie = 1, trWho = 0, trStepsLeft = 0, trMsgKind = 0;
uint32_t trT = 0;
int trSpace(int i) {                                   // 0 plain, 1 root bridge (+2), 2 mud (-1), 3 acorn
  if (i <= 0 || i >= trLen) return 0;
  uint32_t h = hsh(0x7A11, i * 31 + trLen);
  int r = h % 10;
  return r == 0 ? 1 : r == 1 ? 2 : r == 2 ? 3 : 0;
}
void raceInit() {
  static const int tL[5] = {12, 14, 16, 18, 20};
  trLen = tL[gStep()];
  trMe = 0; trPorc = 0; trPhase = 0; trWho = 0; trT = nowMs(); trMsgKind = 0;
}
int trPorcRoll() {
  if (babyAlwaysWins()) return 1 + (int)rnd(2);
  if (ageTier() == 1 && difficulty == 0) return 1 + (int)rnd(5);
  return 1 + (int)rnd(6);
}
void raceUpdate(uint32_t now) {
  uint32_t t = since(now, trT);
  int& pos = trWho == 0 ? trMe : trPorc;
  if (trPhase == 0) {                                  // waiting to roll
    if (trWho == 1 && t > 700) { trPhase = 1; trT = now; trDie = trPorcRoll(); }
    if (trWho == 0 && (evAp)) { trPhase = 1; trT = now; trDie = 1 + (int)rnd(6); beep(900, 30); }
  } else if (trPhase == 1) {                           // die spins
    if (t > 700) { trPhase = 2; trT = now; trStepsLeft = trDie; }
  } else if (trPhase == 2) {                           // hop space by space
    if (t > 220) {
      trT = now;
      if (trStepsLeft > 0 && pos < trLen) { pos++; trStepsLeft--; beep(700 + pos * 20, 15); }
      else {
        int sp = trSpace(pos); trMsgKind = 0;
        if (pos >= trLen) { trPhase = 4; trT = now; return; }
        if (sp == 1) { pos = imin(trLen, pos + 2); trMsgKind = 1; PLAY(J_PICK); }
        else if (sp == 2) { pos = imax(0, pos - 1); trMsgKind = 2; PLAY(J_NO); }
        else if (sp == 3 && trWho == 0) { trMsgKind = 3; PLAY(J_REWARD); }
        trPhase = 3;
      }
    }
  } else if (trPhase == 3) {
    if (t > 700) {
      if (pos >= trLen) { trPhase = 4; trT = now; return; }
      trWho = 1 - trWho; trPhase = 0; trT = now; trMsgKind = 0;
    }
  } else if (trPhase == 4) {
    if (t > 1200) {
      bool won = trMe >= trLen;
      char b[60];
      if (won) snprintf(b, sizeof(b), "%s won the race by %d spaces!", petName(), trLen - trPorc);
      else snprintf(b, sizeof(b), "The porcupine won! %s was %d behind.", petName(), trLen - trMe);
      gameEnd(won ? winTitle() : "Good race!", b, won ? trLen - trPorc : 0, won ? 3 : 1, won ? 14 : 8);
    }
  }
}
void trXY(int i, int* x, int* y) {
  bool w = isWideScreen();
  int cols = w ? 10 : 5;
  int rows = (trLen + 1 + cols - 1) / cols;
  int cw = (SCR_W - 16) / cols, top = w ? 22 : 32, ch = imin(w ? 30 : 36, (SCR_H - top - 34) / imax(1, rows));
  int r = i / cols, c = i % cols;
  if (r % 2) c = cols - 1 - c;
  *x = 8 + c * cw + cw / 2; *y = top + r * ch + ch / 2;
}
void drawPorcupine(int x, int y, uint32_t t) {
  for (int i = -8; i <= 6; i += 3) cv.drawLine(x + i, y - 2, x + i - 3, y - 9 - (i & 1) * 2, rgb(60, 45, 30));
  cv.fillEllipse(x, y, 9, 6, rgb(90, 70, 50));
  cv.fillCircle(x + 8, y + 1, 3, rgb(150, 120, 90)); cv.fillCircle(x + 9, y, 1, TFT_BLACK);
}
void raceDraw(uint32_t now) {
  useSnapshot();
  setScene(0, SCR_H, SCR_H);
  cv.fillScreen(T(C_GRASS));
  cv.fillRect(0, 0, SCR_W, 12, C_MENU);
  char b[40]; snprintf(b, sizeof(b), "Race to %d", trLen);
  textAt(b, 3, 2, 1, C_CREAM);
  for (int i = 0; i <= trLen; i++) {
    int x, y; trXY(i, &x, &y);
    if (i < trLen) { int x2, y2; trXY(i + 1, &x2, &y2); cv.drawLine(x, y, x2, y2, C_TRAILD); cv.drawLine(x, y + 1, x2, y2 + 1, C_TRAILD); }
  }
  for (int i = 0; i <= trLen; i++) {
    int x, y; trXY(i, &x, &y);
    int sp = trSpace(i);
    uint16_t c = i == trLen ? C_GOLD : sp == 1 ? C_TRUNK : sp == 2 ? rgb(80, 60, 40) : sp == 3 ? C_NUTL : C_TRAIL;
    cv.fillCircle(x, y, 6, c); cv.drawCircle(x, y, 6, C_TRAILD);
    if (sp == 3) drawSmallAcorn(x, y, C_NUT);
    if (i == trLen) { cv.drawFastVLine(x + 4, y - 14, 12, C_DARK); cv.fillTriangle(x + 5, y - 14, x + 12, y - 11, x + 5, y - 8, C_RED); }
  }
  int px, py; trXY(trPorc, &px, &py);
  drawPorcupine(px + 4, py - 4, now);
  int mx, my; trXY(trMe, &mx, &my);
  setFur(fur);
  int hop = (trPhase == 2 && trWho == 0) ? (int)(sinf((since(now, trT) / 220.0f) * 3.14f) * 5) : 0;
  drawSquirrel(1, mx - 3, my + 3, now, 3, 0, hop, 0);
  // the die + message
  int dx = SCR_W - 18, dy = SCR_H - 30;
  drawDie(dx, dy, trPhase == 1 ? 1 + (int)((now / 70) % 6) : trDie, 9);
  const char* m = trPhase == 4 ? (trMe >= trLen ? "You win!" : "Porcupine wins!") :
                  trMsgKind == 1 ? "Root bridge! +2" : trMsgKind == 2 ? "Mud! Back 1" : trMsgKind == 3 ? "Acorn spot!" :
                  trWho == 0 ? (trPhase == 0 ? DEV("Enter: roll!", "FRONT: roll!") : "Your turn") : "Porcupine's turn";
  textAt(m, 4, SCR_H - 22, 1, C_DARK);
}

// ============================================================ 14 CROW TIC-TAC-TOE
int8_t tt[9];
int ttCursor = 0, ttGame = 1, ttWins = 0, ttDraws = 0, ttLoss = 0, ttPhase = 0, ttResult = 0, ttLine = -1;
uint32_t ttT = 0;
bool ttMyTurn = true;
const int8_t TT_LINES[8][3] = {{0, 1, 2}, {3, 4, 5}, {6, 7, 8}, {0, 3, 6}, {1, 4, 7}, {2, 5, 8}, {0, 4, 8}, {2, 4, 6}};
int ttWinner(const int8_t* b, int* line) {
  for (int i = 0; i < 8; i++) { int a = b[TT_LINES[i][0]]; if (a && a == b[TT_LINES[i][1]] && a == b[TT_LINES[i][2]]) { if (line) *line = i; return a; } }
  for (int i = 0; i < 9; i++) if (!b[i]) return 0;
  return 3;                                              // full: a draw
}
int ttMinimax(int8_t* b, int who, int depth) {           // 2 = crow, 1 = squirrel; returns score for the crow
  int w = ttWinner(b, nullptr);
  if (w == 2) return 10 - depth; if (w == 1) return depth - 10; if (w == 3) return 0;
  int best = who == 2 ? -100 : 100;
  for (int i = 0; i < 9; i++) if (!b[i]) {
    b[i] = who; int s = ttMinimax(b, 3 - who, depth + 1); b[i] = 0;
    if (who == 2 ? s > best : s < best) best = s;
  }
  return best;
}
int ttCrowMove() {
  static const int tMISS[5] = {70, 50, 30, 15, 6};
  int free_[9], nf = 0;
  for (int i = 0; i < 9; i++) if (!tt[i]) free_[nf++] = i;
  if (nf == 0) return -1;
  if ((int)rnd(100) < tMISS[gStep()]) return free_[rnd(nf)];
  if (nf == 9) { static const int8_t tOPEN[5] = {4, 0, 2, 6, 8}; return tOPEN[rnd(5)]; }   // empty board: no need to think hard
  int best = -1, bs = -100;
  for (int k = 0; k < nf; k++) { int i = free_[k]; tt[i] = 2; int s = ttMinimax(tt, 1, 0); tt[i] = 0; if (s > bs || (s == bs && rnd(2))) { bs = s; best = i; } }
  return best;
}
void ttNewGame(uint32_t now) {
  for (int i = 0; i < 9; i++) tt[i] = 0;
  ttMyTurn = (ttGame % 2) == 1; ttPhase = 0; ttT = now; ttLine = -1; ttCursor = 4;
}
void tttInit() { ttGame = 1; ttWins = ttDraws = ttLoss = 0; ttNewGame(nowMs()); }
int ttNextFree(int from, int dir) { for (int k = 1; k <= 9; k++) { int i = (from + dir * k + 18) % 9; if (!tt[i]) return i; } return from; }
void tttUpdate(uint32_t now) {
  if (ttPhase == 1) {
    if (since(now, ttT) > 1600) {
      if (ttGame >= 3) {
        char b[70]; snprintf(b, sizeof(b), "Won %d, tied %d, lost %d against the crow.", ttWins, ttDraws, ttLoss);
        int sc = ttWins * 2 + ttDraws;
        gameEnd(ttWins > ttLoss ? winTitle() : "Good games!", b, sc, sc / 2, 6 + sc * 2);
        return;
      }
      ttGame++; ttNewGame(now);
    }
    return;
  }
  if (!ttMyTurn) {
    if (since(now, ttT) > 600) { int m = ttCrowMove(); if (m >= 0) tt[m] = 2; PLAY(J_CHUK); ttMyTurn = true; ttT = now; if (tt[ttCursor]) ttCursor = ttNextFree(ttCursor, 1); }
  } else {
    if (tt[ttCursor]) ttCursor = ttNextFree(ttCursor, 1);
    if (evBc) { ttCursor = ttNextFree(ttCursor, 1); PLAY(J_CLICK); }
    if (evBh) { ttCursor = ttNextFree(ttCursor, -1); PLAY(J_CLICK); }
    if ((evAc || evAh) && !tt[ttCursor]) { tt[ttCursor] = 1; PLAY(J_PICK); ttMyTurn = false; ttT = now; }
  }
  int r = ttWinner(tt, &ttLine);
  if (r) {
    ttResult = r; ttPhase = 1; ttT = now;
    if (r == 1) { ttWins++; PLAY(J_REWARD); } else if (r == 2) { ttLoss++; PLAY(J_NO); } else { ttDraws++; ttLine = -1; }
  }
}
void drawCrow(int x, int y, int flap) {
  cv.fillEllipse(x, y, 10, 7, rgb(25, 25, 32)); cv.fillCircle(x + 8, y - 5, 5, rgb(25, 25, 32));
  cv.fillTriangle(x + 12, y - 6, x + 18, y - 4, x + 12, y - 3, rgb(60, 60, 60)); cv.fillCircle(x + 9, y - 6, 1, TFT_WHITE);
  cv.fillTriangle(x - 4, y - 2, x + 4, y - 2, x - 2, y - 10 + flap * 6, rgb(45, 45, 55));
}
void tttDraw(uint32_t now) {
  bool w = isWideScreen();
  cv.fillScreen(T(C_GRASS));
  cv.fillRect(0, 0, SCR_W, 12, C_MENU);
  char b[40]; snprintf(b, sizeof(b), "Game %d/3  W%d T%d L%d", ttGame, ttWins, ttDraws, ttLoss);
  textAt(b, 3, 2, 1, C_CREAM);
  int sz = imin(w ? SCR_H - 30 : SCR_W - 20, 105), cell = sz / 3;
  int x0 = w ? 16 : (SCR_W - sz) / 2, y0 = w ? 16 : 30;
  cv.fillRoundRect(x0 - 4, y0 - 4, sz + 8, sz + 8, 6, C_TRUNK);
  cv.fillRoundRect(x0 - 2, y0 - 2, sz + 4, sz + 4, 5, C_NUTL);
  for (int i = 1; i < 3; i++) { cv.fillRect(x0 + i * cell - 1, y0, 2, sz, C_TRUNKD); cv.fillRect(x0, y0 + i * cell - 1, sz, 2, C_TRUNKD); }
  for (int i = 0; i < 9; i++) {
    int cx = x0 + (i % 3) * cell + cell / 2, cy = y0 + (i / 3) * cell + cell / 2;
    if (tt[i] == 1) drawBigAcorn(cx, cy, C_NUT);
    else if (tt[i] == 2) { cv.drawLine(cx - 8, cy + 8, cx + 8, cy - 8, C_DARK); cv.drawLine(cx - 7, cy + 8, cx + 9, cy - 8, C_DARK);
                           cv.fillTriangle(cx + 2, cy - 8, cx + 9, cy - 9, cx + 6, cy - 3, rgb(25, 25, 32)); }   // a black feather
    if (i == ttCursor && ttMyTurn && ttPhase == 0) cv.drawRoundRect(x0 + (i % 3) * cell + 2, y0 + (i / 3) * cell + 2, cell - 4, cell - 4, 4, TFT_YELLOW);
  }
  if (ttLine >= 0 && ttPhase == 1) {
    int a = TT_LINES[ttLine][0], c = TT_LINES[ttLine][2];
    cv.drawLine(x0 + (a % 3) * cell + cell / 2, y0 + (a / 3) * cell + cell / 2, x0 + (c % 3) * cell + cell / 2, y0 + (c / 3) * cell + cell / 2, C_RED);
  }
  int crx = w ? SCR_W - 40 : SCR_W - 24, cry = w ? 40 : SCR_H - 50;
  drawCrow(crx, cry, (now / 200) % 2);
  const char* m = ttPhase == 1 ? (ttResult == 1 ? "You win!" : ttResult == 2 ? "Crow wins!" : "A tie!") : ttMyTurn ? "Your turn" : "Crow thinks...";
  if (w) { textCX(m, crx - 10, 66, 1, C_DARK); }
  else textC(m, SCR_H - 26, 1, C_DARK);
  gameHelp(DEV("\x1B\x1A move  Enter: place", "SIDE move FRONT place"));
}

// ============================================================ GAMES: ACTION & TIMING
bool anyHeld() {
  if (IS_CARDPUTER) return keyHeld(' ') || keyHeld('/') || keyHeld(';') || keyHeld('.');
  return M5.BtnA.isPressed() || M5.BtnB.isPressed();
}
float gDt(uint32_t now) { float dt = clampf(since(now, gLast) / 1000.0f, 0, 0.1f); gLast = now; return dt; }
void drawLives(int n, int y) { for (int i = 0; i < n; i++) drawHeart(SCR_W - 8 - i * 11, y, C_RED); }
void drawTimeBar(uint32_t left, uint32_t total, int y) {
  cv.fillRect(3, y, SCR_W - 6, 4, TFT_DARKGREY);
  cv.fillRect(3, y, (int)((SCR_W - 6) * (long)left / (long)imax(1, total)), 4, TFT_GREEN);
}

// ============================================================ 5 WOODCHUCK WHACK-A-MOLE
int whN = 3, whCur = 0, whScore = 0, whMiss = 0, whTiltCol = -1;
bool whTilt = false;            // StickS3: tilt left/right to aim (B still steps)
int8_t whUp[6];                // 0 down, 1 woodchuck, 2 skunk (don't boop!)
uint32_t whUpT[6], whBoopT[6], whSpawn = 0, whUpMs = 1500, whDizzyUntil = 0;
void whackInit() {
  static const int tN[5] = {3, 3, 4, 5, 6};
  static const int tU[5] = {2700, 2175, 1725, 1380, 1140};   // 1.5x longer than 1.0, so there's time to move to them (12/4)
  whN = tN[gStep()]; whUpMs = tU[gStep()];
  whTilt = tiltCal;                                        // StickS3, or a Cardputer ADV whose tilt was set up
  if (whTilt && !isWideScreen()) whN = imin(whN, 4);      // one row of holes so tilting maps straight across
  whTiltCol = -1;
  for (int i = 0; i < 6; i++) { whUp[i] = 0; whBoopT[i] = 0; }
  whCur = 0; whScore = 0; whMiss = 0; whSpawn = nowMs() + 1500; whDizzyUntil = 0;
}
void whXY(int i, int* x, int* y) {
  bool w = isWideScreen();
  if (w || whN <= 3 || whTilt) { int sp = SCR_W / whN; *x = sp / 2 + i * sp; *y = w ? SCR_H - 34 : SCR_H - 60; return; }
  int perRow = (whN + 1) / 2, row = i / perRow, col = i % perRow;
  int n = row == 0 ? perRow : whN - perRow, sp = SCR_W / n;
  *x = sp / 2 + col * sp; *y = SCR_H - 100 + row * 50;
}
void whackUpdate(uint32_t now) {
  uint32_t el = since(now, gT0);
  if (whTilt) tiltBaselineTick(now);
  if (el > 32000) {
    char b[60]; snprintf(b, sizeof(b), "Booped %d woodchuck noses!", whScore);
    gameEnd(whScore >= 8 ? winTitle() : "Good boops!", b, whScore, whScore / 3, 6 + imin(whScore, 14));
    return;
  }
  if (el < 2000) return;
  if ((int32_t)(now - whSpawn) >= 0) {
    int tries = 6;
    while (tries--) {
      int i = (int)rnd(whN);
      if (whUp[i]) continue;
      whUp[i] = (gStep() >= 2 && rnd(100) < 15) ? 2 : 1; whUpT[i] = now; break;
    }
    whSpawn = now + (uint32_t)(whUpMs * (0.45f + rnd(40) / 100.0f));
  }
  for (int i = 0; i < whN; i++) if (whUp[i] && since(now, whUpT[i]) > whUpMs) { if (whUp[i] == 1) whMiss++; whUp[i] = 0; }
  if (whTilt && el > 800) {                                  // tilt picks the hole; only a change of hole moves the cursor
    int col = clampi((int)lroundf((tiltValue() + 1) * 0.5f * (whN - 1)), 0, whN - 1);
    if (col != whTiltCol) { if (whTiltCol >= 0) { whCur = col; beep(900, 10); } whTiltCol = col; }
  }
  bool left = IS_CARDPUTER ? evLeft : false;
  if (evBp) { whCur = (whCur + 1) % whN; beep(900, 10); }
  if (left) { whCur = (whCur + whN - 1) % whN; beep(900, 10); }
  if (evAp && (int32_t)(now - whDizzyUntil) >= 0) {        // dizzy: boops don't count for 1 s
    whBoopT[whCur] = now;
    if (whUp[whCur] == 1) { whScore++; whUp[whCur] = 0; PLAY(J_SQUEAK); }
    else if (whUp[whCur] == 2) { whScore = imax(0, whScore - 2); whUp[whCur] = 0; PLAY(J_NO); toast("Pee-yew! A skunk!"); }
    else { whScore = imax(0, whScore - 1); whDizzyUntil = now + 1000; PLAY(J_NO); }   // booped an empty hole: -1 and dizzy (no mashing one hole, 12/4)
  }
}
void drawWoodchuck(int x, int y, int up, bool skunk) {
  int top = y - up;
  uint16_t fur_ = skunk ? rgb(20, 20, 25) : rgb(130, 95, 60);
  cv.fillRoundRect(x - 9, top, 18, up + 2, 7, fur_);
  if (up < 6) return;
  if (skunk) cv.fillRect(x - 2, top, 4, up, TFT_WHITE);
  cv.fillCircle(x - 6, top + 2, 3, fur_);
  cv.fillCircle(x + 6, top + 2, 3, fur_);
  cv.fillCircle(x - 4, top + 6, 1, TFT_BLACK); cv.fillCircle(x + 4, top + 6, 1, TFT_BLACK);
  cv.fillCircle(x, top + 10, 2, skunk ? C_PINK : rgb(60, 30, 20));
  if (!skunk) cv.fillRect(x - 2, top + 13, 4, 3, TFT_WHITE);
}
void whackDraw(uint32_t now) {
  useSnapshot();
  bool w = isWideScreen();
  setScene(0, w ? SCR_H - 50 : SCR_H - 116, SCR_H);
  drawPlace(2, 0, now);
  cv.fillRect(0, w ? SCR_H - 50 : SCR_H - 116, SCR_W, SCR_H, T(C_GRASS));
  for (int i = 0; i < whN; i++) {
    int x, y; whXY(i, &x, &y);
    cv.fillEllipse(x, y + 2, 15, 6, rgb(60, 40, 20));
    if (whUp[i]) {
      uint32_t t = since(now, whUpT[i]);
      int up = t < 150 ? (int)(t * 18 / 150) : t > whUpMs - 150 ? (int)((whUpMs - t) * 18 / 150) : 18;
      cv.setClipRect(0, 0, SCR_W, y + 2);
      drawWoodchuck(x, y, clampi(up, 0, 18), whUp[i] == 2);
      cv.clearClipRect();
    }
    cv.fillEllipse(x, y + 3, 15, 3, rgb(90, 60, 30));
    if (i == whCur) {
      bool boop = since(now, whBoopT[i]) < 120;
      int py = y - 30 + (boop ? 12 : 0);
      setFur(fur);
      cv.fillCircle(x, py, 6, F_OUT); cv.fillCircle(x, py, 5, F_BODY);
      if ((int32_t)(now - whDizzyUntil) < 0) {                 // dizzy stars circle the paw
        for (int k = 0; k < 3; k++) { float a = now / 120.0f + k * 2.09f; drawSparkle(x + (int)(cosf(a) * 11), py - 4 + (int)(sinf(a) * 4), 2, TFT_YELLOW); }
      }
      cv.fillTriangle(x, y + 10, x - 5, y + 16, x + 5, y + 16, TFT_YELLOW);
    }
  }
  char b[40]; snprintf(b, sizeof(b), "Boops %d", whScore);
  cv.fillRect(0, 0, SCR_W, 12, C_MENU);
  textAt(b, 3, 2, 1, C_CREAM);
  uint32_t el = since(now, gT0);
  if (el < 2000) textC("Boop the noses!", 18, 1, C_DARK);
  else if ((int32_t)(now - whDizzyUntil) < 0) textC("Empty hole! -1  Dizzy!", 18, 1, C_RED);
  else drawTimeBar(32000 - imin(el, 32000), 30000, 13);
  gameHelp(DEV("\x1B\x1A move  Enter: boop", whTilt ? "Tilt aim FRONT boop" : "SIDE move FRONT boop"));
}

// ============================================================ 6 HERON FISHING
struct Fish { float x; int8_t dir, kind, depth; bool on; };   // kind 0 perch 1 bass 2 old boot
Fish fi[4];
int fiStrikes = 0, fiMax = 8, fiScore = 0, fiCaught = 0, fiLastKind = -1;
uint32_t fiStrikeT = 0, fiSpawn = 0;
int fiZone = 12;
float fiSpeed = 30;
int riverTop() { return isWideScreen() ? 62 : 110; }
void heronInit() {
  static const int tZ[5] = {18, 14, 11, 9, 8};
  static const int tS[5] = {22, 30, 40, 52, 60};
  fiZone = tZ[gStep()]; fiSpeed = tS[gStep()] * SCR_W / 135.0f;
  for (int i = 0; i < 4; i++) fi[i].on = false;
  fiStrikes = 0; fiScore = 0; fiCaught = 0; fiStrikeT = 0; fiSpawn = nowMs() + 800; fiLastKind = -1;
}
void heronUpdate(uint32_t now) {
  float dt = gDt(now);
  if ((int32_t)(now - fiSpawn) >= 0) {
    for (int i = 0; i < 4; i++) if (!fi[i].on) {
      fi[i].on = true; fi[i].dir = rnd(2) ? 1 : -1; fi[i].x = fi[i].dir > 0 ? -16 : SCR_W + 16;
      int r = (int)rnd(100); fi[i].kind = r < 15 ? 1 : (r < 22 && gStep() >= 1) ? 2 : 0; fi[i].depth = (int)rnd(3);
      break;
    }
    fiSpawn = now + 900 + rnd(1200);
  }
  for (int i = 0; i < 4; i++) if (fi[i].on) {
    fi[i].x += fi[i].dir * fiSpeed * (fi[i].kind == 1 ? 1.4f : fi[i].kind == 2 ? 0.6f : 1.0f) * dt;
    if (fi[i].x < -24 || fi[i].x > SCR_W + 24) fi[i].on = false;
  }
  if (fiStrikeT && since(now, fiStrikeT) < 700) return;
  if (fiStrikeT && fiStrikes >= fiMax) {
    char b[60]; snprintf(b, sizeof(b), "Caught %d fish!", fiCaught);
    gameEnd(fiCaught >= 4 ? winTitle() : "Nice fishing!", b, fiScore, fiScore / 2, 6 + fiScore * 2);
    return;
  }
  if (evAp) {
    fiStrikes++; fiStrikeT = now; fiLastKind = -1;
    int cx = SCR_W / 2;
    for (int i = 0; i < 4; i++) if (fi[i].on && fabsf(fi[i].x - cx) < fiZone + (babyAlwaysWins() ? 6 : 0)) {
      fiLastKind = fi[i].kind; fi[i].on = false;
      if (fi[i].kind == 2) PLAY(J_SPLASH); else { fiScore += fi[i].kind == 1 ? 2 : 1; fiCaught++; PLAY(J_REWARD); }
      break;
    }
    if (fiLastKind < 0) PLAY(J_SPLASH);
  }
}
void drawFish(int x, int y, int dir, int kind) {
  if (kind == 2) { cv.fillRect(x - 4, y - 6, 6, 9, rgb(70, 50, 35)); cv.fillRect(x - 4, y + 1, 11 * dir, 4, rgb(70, 50, 35)); return; }
  uint16_t c = kind == 1 ? rgb(70, 110, 60) : rgb(200, 170, 70);
  cv.fillEllipse(x, y, 9, 4, c);
  cv.fillTriangle(x - dir * 8, y, x - dir * 14, y - 4, x - dir * 14, y + 4, c);
  cv.fillCircle(x + dir * 5, y - 1, 1, TFT_BLACK);
  if (kind == 0) for (int i = -4; i <= 2; i += 3) cv.drawFastVLine(x + i, y - 3, 6, rgb(120, 110, 40));
}
void heronDraw(uint32_t now) {
  useSnapshot();
  int rt = riverTop();
  setScene(0, rt, SCR_H);
  drawPlace(0, 0, now);
  cv.fillRect(0, rt, SCR_W, SCR_H - rt, T(C_RIVER));
  for (int i = 0; i < 8; i++) cv.drawFastHLine((i * 37 + now / 40) % SCR_W, rt + 6 + (i * 13) % (SCR_H - rt - 10), 8, T(C_RIVERL));
  int dh = (SCR_H - rt - 20) / 3;
  for (int i = 0; i < 4; i++) if (fi[i].on) drawFish((int)fi[i].x, rt + 14 + fi[i].depth * dh, fi[i].dir, fi[i].kind);
  int cx = SCR_W / 2;
  cv.fillRect(0, rt - 6, cx + 14, 6, C_TRUNK); cv.drawFastHLine(0, rt - 1, cx + 14, C_TRUNKD);  // a log over the river
  drawHeron(SCR_W - 22, rt - 4);
  bool strike = fiStrikeT && since(now, fiStrikeT) < 450;
  setFur(fur);
  drawSquirrel(imax(1, stage), cx - 6, rt - 6, now, strike ? 4 : 3, 0, 0, 0);
  cv.drawFastVLine(cx, rt - 4, strike ? SCR_H - rt : 8, C_TRUNKD);       // the paw reaches
  cv.drawRect(cx - fiZone, rt + 2, fiZone * 2, SCR_H - rt - 4, rgb(150, 210, 240));
  if (strike) {
    const char* m = fiLastKind == 2 ? "An old boot!" : fiLastKind == 1 ? "A bass! +2" : fiLastKind == 0 ? "A perch!" : "Splash! Missed";
    textC(m, rt - 26, 1, C_DARK);
  }
  cv.fillRect(0, 0, SCR_W, 12, C_MENU);
  char b[40]; snprintf(b, sizeof(b), "Fish %d  Tries %d/%d", fiCaught, fiStrikes, fiMax);
  textAt(b, 3, 2, 1, C_CREAM);
  gameHelp(DEV("Enter: grab!", "FRONT: grab!"));
}

// ============================================================ 9 TURKEY NUT CATCH (tilt or A/B)
#define CMAX 8
float cix[CMAX], ciy[CMAX], cpx = 0;
int8_t cit[CMAX];
int cScore = 0, cLives = 3, cPhase = 0;
uint32_t cSpawnT = 0, cFlash = 0, cPhaseStart = 0;
float cDm = 1;
int catchGY() { return SCR_H - 16; }
void catchInit() {
  static const float tD[5] = {0.6f, 0.75f, 1.0f, 1.2f, 1.35f};
  static const int tL[5] = {5, 5, 3, 3, 3};
  cDm = tD[gStep()]; cLives = tL[gStep()];
  for (int i = 0; i < CMAX; i++) { cit[i] = 0; ciy[i] = -20; cix[i] = 0; }
  cpx = SCR_W / 2; cScore = 0; cPhase = 0;
  cPhaseStart = nowMs(); cSpawnT = cPhaseStart; cFlash = 0;
}
void catchEnd() {
  char b[60]; snprintf(b, sizeof(b), "Caught %d points of nuts!", cScore);
  gameEnd(cScore >= 15 ? winTitle() : "Nice catch!", b, cScore, cScore / 4, 6 + imin(cScore / 2, 14));
}
void catchUpdate(uint32_t now) {
  float dt = gDt(now);
  tiltBaselineTick(now);
  uint32_t pt = since(now, cPhaseStart);
  int w = squirrelW(), gy = catchGY();
  bool aD, bD; steerKeys(&aD, &bD);
  float sideSpeed = 120 * SCR_W / 135.0f;
  if (aD || bD) { if (aD) cpx -= sideSpeed * dt; if (bD) cpx += sideSpeed * dt; }
  else if (tiltCal) { float target = SCR_W / 2 + tiltValue() * (SCR_W / 2 - w / 2); cpx += (target - cpx) * clampf(dt * 10, 0, 1); }
  cpx = clampf(cpx, w / 2 + 2, SCR_W - w / 2 - 14);
  if (cPhase == 0) { if (pt > 2400) { cPhase = 1; cPhaseStart = now; cSpawnT = now; beep(1500, 100); } return; }
  float el = pt / 1000.0f;
  if (pt >= 30000) { catchEnd(); return; }
  float fallScale = (gy - 14) / 210.0f;
  float speed = (70 + el * 3.2f) * cDm * fallScale;
  uint32_t interval = (uint32_t)(imax(330, 900 - (int)(el * 18)) / cDm);
  if (SCR_W > 200) interval = interval * 3 / 4;
  if (since(now, cSpawnT) > interval) {
    cSpawnT = now;
    for (int i = 0; i < CMAX; i++) if (cit[i] == 0) {
      int r = (int)rnd(100), pine = gStep() >= 3 ? 30 : 20;
      if (gStep() <= 1 && el < 10) pine = 0;
      cit[i] = (r < pine) ? 3 : (r < pine + 12) ? 2 : 1;
      cix[i] = 12 + (int)rnd(SCR_W - 24); ciy[i] = 14;
      break;
    }
  }
  int h = squirrelH();
  for (int i = 0; i < CMAX; i++) {
    if (cit[i] == 0) continue;
    ciy[i] += speed * (cit[i] == 2 ? 1.25f : 1.0f) * dt;
    bool inX = fabsf(cix[i] - cpx) < (w / 2 + 9);
    if (inX && ciy[i] > gy - h - 4 && ciy[i] < gy - 3) {
      if (cit[i] == 3) { cLives--; cFlash = now; beep(250, 150); if (cLives <= 0) { cit[i] = 0; catchEnd(); return; } }
      else { cScore += (cit[i] == 2) ? 3 : 1; beep(cit[i] == 2 ? 1800 : 1200, 40); }
      cit[i] = 0;
    } else if (ciy[i] > SCR_H + 10) cit[i] = 0;
  }
}
void catchDraw(uint32_t now) {
  useSnapshot();
  bool flash = cFlash != 0 && since(now, cFlash) < 200;
  bool w = isWideScreen();
  int gy = catchGY();
  cv.fillScreen(flash ? rgb(120, 40, 40) : skyColor());
  cv.fillRect(0, 0, SCR_W, 8, T(C_TREE));
  for (int i = 0; i <= SCR_W / 26; i++) cv.fillCircle(i * 26 + 6, 8, 12, leafCol((i % 2) ? C_TREE : C_TREE2, i));
  cv.fillRect(0, gy, SCR_W, SCR_H - gy, snapSnow ? C_SNOW : T(C_TRAIL));
  cv.fillRect(0, gy, SCR_W, 4, snapSnow ? C_SNOWS : T(C_GRASS));
  for (int i = 0; i < CMAX; i++) {
    if (cit[i] == 0) continue;
    int x = (int)cix[i], y = (int)ciy[i];
    if (cit[i] == 1) drawBigAcorn(x, y, C_NUT);
    else if (cit[i] == 2) { drawBigAcorn(x, y, C_GOLD); drawSparkle(x + 9, y - 8, 2, TFT_WHITE); }
    else drawPinecone(x, y);
  }
  drawPet((int)cpx, gy, now, cPhase == 1 ? 4 : 0, 0, 0);
  char b[24]; snprintf(b, sizeof(b), "Score %d", cScore);
  textAt(b, 3, 22, 1, TFT_WHITE);
  drawLives(cLives, 24);
  if (cPhase == 0) {
    int n = imax(1, 3 - (int)(since(now, cPhaseStart) / 800));
    char cd[4]; snprintf(cd, sizeof(cd), "%d", n);
    bool still = since(now, cPhaseStart) < 700;
    const char* how = IS_CARDPUTER ? (tiltCal ? "Tilt, or \x1B \x1A keys" : "Move with \x1B and \x1A") : (tiltCal ? "Tilt to move" : "FRONT=left SIDE=right");
    if (w) {
      textC("Catch the acorns!", 34, 1, C_DARK); textC("Avoid pinecones!", 44, 1, C_RED);
      textC(tiltCal && still ? "Hold still..." : how, 55, 1, C_DARK); textC(cd, 66, 2, C_GOLD);
    } else {
      textC("Catch the acorns!", 70, 1, TFT_WHITE); textC(cd, 90, 4, C_GOLD);
      textC(how, 130, 1, TFT_WHITE); textC("Avoid pinecones!", 142, 1, C_RED);
      if (tiltCal) textC(still ? "Hold still..." : "Try it now!", 154, 1, C_DARK);
    }
  } else drawTimeBar(30000 - imin(since(now, cPhaseStart), 30000), 30000, 13);
}

// ============================================================ 17 BLUE JAY ACORN DROP
float dSqX = 30, dSqV = 60, dAx = 0, dAy = 0, dAv = 0, dJayX = -40;
int dLeft = 10, dScore = 0, dState = 0, dResult = 0, dLives = 3, dBig = 0;
uint32_t dT = 0, dFlash = 0;
bool dJay = false;
int dropGY()     { return isWideScreen() ? SCR_H - 14 : 214; }
int dropBranch() { return isWideScreen() ? 18 : 34; }
float dropStart() { return isWideScreen() ? (dBig ? 38 : 34) : (dBig ? 56 : 52); }
float dropScale() {
  float tall = 214 - squirrelH() - 52.0f, nowH = dropGY() - squirrelH() - (isWideScreen() ? 34.0f : 52.0f);
  return clampf(nowH / tall, 0.25f, 1.0f);
}
float dropJayY() { return isWideScreen() ? (dropStart() + dropGY() - squirrelH()) / 2 : 120; }
void nextDropAcorn() { dAx = 24 + (int)rnd(SCR_W - 48); dBig = rnd(100) < 40 ? 1 : 0; dAy = dropStart(); dAv = 0; dState = 0; }
void drawDropAcorn(int x, int y) { if (dBig) drawHugeAcorn(x, y, C_NUT); else drawBigAcorn(x, y, C_NUT); }
void dropInit() {
  static const int tV[5] = {42, 55, 68, 90, 105};
  float ws = SCR_W / 135.0f;
  dSqX = 30; dSqV = tV[gStep()] * ws;
  dLeft = 10; dScore = 0; dJayX = -40; dFlash = 0; dJay = gStep() >= 3;
  dLives = gStep() <= 1 ? 5 : 3;
  nextDropAcorn(); dT = nowMs();
}
void dropEnd() {
  char b[60]; snprintf(b, sizeof(b), "Caught %d of 10!", dScore);
  gameEnd(dLives <= 0 ? "Out of hearts" : winTitle(), b, dScore, dScore / 2, 6 + dScore);
}
void dropUpdate(uint32_t now) {
  float dt = gDt(now);
  int w = squirrelW(), gy = dropGY();
  dSqX += dSqV * dt;
  if (dSqX < w / 2 + 4) { dSqX = w / 2 + 4; dSqV = fabsf(dSqV); }
  if (dSqX > SCR_W - w / 2 - 16) { dSqX = SCR_W - w / 2 - 16; dSqV = -fabsf(dSqV); }
  if (dJay) { dJayX += 70 * (SCR_W / 135.0f) * dt; if (dJayX > SCR_W + 200) dJayX = -40; }
  if (dState == 0) {
    if (shaken || evAp) { dState = 1; dAv = 0; beep(700, 40); }
  } else if (dState == 1) {
    dAv += (dBig ? 840 : 300) * dropScale() * dt;
    dAy += dAv * dt;
    if (dJay && fabsf(dAy - dropJayY()) < 10 && fabsf(dJayX - dAx) < 16) { dState = 2; dResult = 2; dT = now; dLives--; dFlash = now; beep(250, 150); }
    else if (dAy >= gy - squirrelH() - 2 - (dBig ? 4 : 0)) {
      float reach = w / 2 + (gStep() <= 1 ? 12 : gStep() >= 3 ? 3 : 7) + (dBig ? 4 : 0);
      if (fabsf(dSqX - dAx) < reach) { dScore++; dResult = 1; PLAY(J_REWARD); }
      else if (dAy >= gy - 4) { dResult = 0; dLives--; dFlash = now; beep(250, 150); }
      else return;
      dState = 2; dT = now;
    }
  } else if (since(now, dT) > 800) {
    dLeft--;
    if (dLeft <= 0 || dLives <= 0) { dropEnd(); return; }
    nextDropAcorn();
  }
}
void dropDraw(uint32_t now) {
  useSnapshot();
  bool w = isWideScreen();
  int gy = dropGY(), br = dropBranch();
  bool flash = dFlash != 0 && since(now, dFlash) < 250;
  cv.fillScreen(flash ? rgb(120, 40, 40) : skyColor());
  cv.fillRect(0, gy, SCR_W, SCR_H - gy, snapSnow ? C_SNOW : T(C_TRAIL));
  cv.fillRect(0, gy, SCR_W, 4, snapSnow ? C_SNOWS : T(C_GRASS));
  cv.fillRect(0, br, SCR_W, 6, C_TRUNK);
  cv.drawFastHLine(0, br + 5, SCR_W, C_TRUNKD);
  for (int i = 0; i <= SCR_W / 27; i++) cv.fillCircle(i * 27 + 4, br - 6, w ? 10 : 13, leafCol((i % 2) ? C_TREE : C_TREE2, i));
  char b[32]; snprintf(b, sizeof(b), "Caught %d  Left %d", dScore, dLeft);
  textAt(b, 3, w ? 2 : 4, 1, TFT_WHITE);
  for (int i = 0; i < dLives; i++) drawHeart(SCR_W - 8 - i * 11, w ? 4 : 17, C_RED);
  if (dJay) drawBird((int)dJayX, (int)dropJayY(), (now / 100) % 2, C_JAY, rgb(40, 80, 170));
  int msgY = w ? 46 : 100;
  if (dState == 0) { cv.drawLine(dAx, br + 6, dAx, br + (dBig ? 7 : 10), C_TRUNKD); drawDropAcorn(dAx, (int)dAy + (int)(sinf(now * 0.008f) * 1.5f)); }
  else if (dState == 1) drawDropAcorn(dAx, (int)dAy);
  else {
    if (dResult == 1) { drawSparkle(dAx, gy - squirrelH() - 10, 5, C_GOLD); textC("Got it!", msgY, 2, C_DARK); }
    else if (dResult == 2) textC("The jay took it!", msgY, 1, C_RED);
    else { drawDropAcorn(dAx, gy - (dBig ? 10 : 4)); textC("Missed!", msgY, 2, C_RED); }
  }
  drawPet((int)dSqX, gy, now, (dState == 2 && dResult == 1) ? 4 : 3, 0, ((now / 110) % 2) * 3);
  if (dState == 0) textC(dBig ? "Big one! Falls fast!" : DEV("Space: drop it!", "Shake or FRONT: drop!"), SCR_H - 12, 1, C_DARK);
}

// ============================================================ 11 WOODPECKER SIMON SAYS
// Two trees: left (A / ,) and right (B / /). Copy the woodpecker's knocks.
uint8_t smSeq[32];
int smLen = 2, smShow = 0, smIn = 0, smPhase = 0, smBest = 0, smLit = -1;
uint32_t smT = 0, smMs = 550;
void simonInit() {
  static const int tM[5] = {650, 560, 470, 390, 330};
  smMs = tM[gStep()];
  for (int i = 0; i < 32; i++) smSeq[i] = (uint8_t)rnd(2);
  smLen = 2; smPhase = 0; smShow = 0; smIn = 0; smBest = 0; smT = nowMs() + 600; smLit = -1;
}
void smKnock(int side) { beep(side ? 880 : 520, 90); }
void simonUpdate(uint32_t now) {
  if (smPhase == 0) {                                    // the woodpecker shows the pattern
    if ((int32_t)(now - smT) < 0) return;
    uint32_t t = since(now, smT);
    int step = (int)(t / smMs);
    bool on = (t % smMs) < smMs * 6 / 10;
    if (step >= smLen) { smPhase = 1; smIn = 0; smLit = -1; return; }
    int want = on ? smSeq[step] : -1;
    if (want != smLit && want >= 0) smKnock(want);
    smLit = want;
  } else if (smPhase == 1) {
    bool l = evAp || (IS_CARDPUTER && evLeft);
    bool r = !l && (evBp || (IS_CARDPUTER && evRight));
    if (smLit >= 0 && since(now, smT) > 180) smLit = -1;
    if (l || r) {
      int side = r ? 1 : 0;
      smLit = side; smT = now; smKnock(side);
      if (smSeq[smIn] != side) { smPhase = 3; smT = now; PLAY(J_NO); return; }
      smIn++;
      if (smIn >= smLen) { smBest = smLen; smPhase = 2; smT = now; }
    }
  } else if (smPhase == 2) {
    if (since(now, smT) > 800) {
      if (smLen >= 30) { smPhase = 3; smT = now; return; }
      smLen++; smPhase = 0; smT = now + 300; smLit = -1; PLAY(J_PICK);
    }
  } else if (smPhase == 3) {
    if (since(now, smT) > 1300) {
      char b[60]; snprintf(b, sizeof(b), "You copied %d knocks in a row!", smBest);
      gameEnd(smBest >= 6 ? winTitle() : "Good listening!", b, smBest, smBest / 3, 6 + smBest);
    }
  }
}
void simonDraw(uint32_t now) {
  useSnapshot();
  bool w = isWideScreen();
  int gy = SCR_H - 14;
  setScene(0, gy, SCR_H);
  drawPlace(2, 0, now);
  int tx[2] = {SCR_W / 4, SCR_W * 3 / 4};
  for (int s = 0; s < 2; s++) {
    bool lit = smLit == s;
    cv.fillRoundRect(tx[s] - 12, 20, 24, gy - 20, 4, lit ? C_NUTL : C_TRUNK);
    cv.drawFastVLine(tx[s] - 5, 30, gy - 40, C_TRUNKD);
    if (lit) { drawSparkle(tx[s] + (s ? -16 : 16), 60, 4, TFT_YELLOW); }
    textCX(s ? DEV("\x1A", "SIDE") : DEV("\x1B", "FRONT"), tx[s], gy - 26, IS_CARDPUTER ? 2 : 1, C_CREAM);
  }
  // the woodpecker hops to the tree it knocks on
  if (smPhase == 0 && smLit >= 0) drawWoodpecker(tx[smLit] + (smLit ? -14 : 14), 55, now);
  else drawWoodpecker(SCR_W / 2, 30, now);
  cv.fillRect(0, 0, SCR_W, 12, C_MENU);
  char b[40]; snprintf(b, sizeof(b), "Knocks %d  Best %d", smLen, smBest);
  textAt(b, 3, 2, 1, C_CREAM);
  const char* m = smPhase == 0 ? "Listen..." : smPhase == 1 ? "Your turn!" : smPhase == 2 ? "Yes!" : "Oops!";
  textC(m, w ? 70 : 100, w ? 1 : 2, smPhase == 3 ? C_RED : C_DARK);
}

// ============================================================ 12 FOX RED LIGHT GREEN LIGHT
// Hold to sneak. When the fox looks, let go AND hold the stick still.
float fxPos = 0, fxJit = 0, fxPrev[3] = {0, 0, 0};
int fxState = 0, fxLives = 3, fxCaughtN = 0;    // fox: 0 back turned, 1 ears twitch, 2 looking, 3 fake twitch
uint32_t fxT = 0, fxDur = 2000, fxWarn = 800, fxCaughtT = 0;
bool fxMoving = false;
void foxInit() {
  static const int tWN[5] = {1000, 850, 650, 480, 380};
  fxWarn = tWN[gStep()];
  fxPos = 0; fxState = 0; fxT = nowMs(); fxDur = 2500; fxLives = 3; fxCaughtN = 0; fxCaughtT = 0;
  for (int i = 0; i < 3; i++) fxPrev[i] = fv[i];
}
void foxNext(uint32_t now) {
  fxT = now;
  if (fxState == 0) { fxState = (gStep() >= 3 && rnd(100) < 25) ? 3 : 1; fxDur = fxWarn; }
  else if (fxState == 1) { fxState = 2; fxDur = 1300 + rnd(1300); }
  else { fxState = 0; fxDur = 1400 + rnd(gStep() >= 2 ? 2200 : 3000); }
}
void foxUpdate(uint32_t now) {
  float dt = gDt(now);
  float j = 0; for (int i = 0; i < 3; i++) { j += fabsf(fv[i] - fxPrev[i]); fxPrev[i] = fv[i]; }
  fxJit += (j - fxJit) * 0.25f;
  bool held = anyHeld();
  fxMoving = held || fxJit > 0.05f;
  uint32_t el = since(now, gT0);
  if (el < 1500) return;
  if (fxCaughtT && since(now, fxCaughtT) < 1200) return;
  fxCaughtT = 0;
  if (since(now, fxT) > fxDur) foxNext(now);
  if (held) fxPos += (12 + gStep() * 2) * dt;
  if (fxState == 2 && since(now, fxT) > 180 && fxMoving) {         // caught moving
    fxLives--; fxCaughtN++; fxCaughtT = now; PLAY(J_NO);
    fxPos = (ageTier() <= 1) ? imax(0, (int)fxPos - 30) : 0;
    fxState = 0; fxT = now; fxDur = 2200;
    if (fxLives <= 0) { gameEnd("The fox saw you!", "Out of tries. Sneakier next time!", 0, 0, 6); return; }
  }
  if (fxPos >= 100) {
    int secs = (int)(el / 1000);
    char b[60]; snprintf(b, sizeof(b), "%s reached the acorns in %d seconds!", petName(), secs);
    gameEnd(winTitle(), b, imax(1, 120 - secs) + fxLives * 10, 1 + fxLives, 10 + fxLives * 3);
  }
}
void drawFox(int x, int gy, int state, uint32_t now) {
  uint16_t o = rgb(210, 90, 30);
  cv.fillEllipse(x, gy - 12, 14, 9, o);
  cv.fillEllipse(x + 16, gy - 10, 10, 5, o); cv.fillCircle(x + 24, gy - 10, 4, TFT_WHITE);      // tail
  int hx = x - 12, hy = gy - 22;
  cv.fillCircle(hx, hy, 8, o);
  int twitch = (state == 1 || state == 3) && ((now / 90) % 2) ? -3 : 0;
  cv.fillTriangle(hx - 7, hy - 4, hx - 4, hy - 14 + twitch, hx - 1, hy - 6, o);
  cv.fillTriangle(hx + 1, hy - 6, hx + 4, hy - 14 - twitch, hx + 7, hy - 4, o);
  if (state == 2) { cv.fillCircle(hx - 3, hy, 2, TFT_BLACK); cv.fillCircle(hx + 3, hy, 2, TFT_BLACK); cv.fillTriangle(hx - 3, hy + 3, hx + 3, hy + 3, hx, hy + 6, TFT_WHITE); cv.fillCircle(hx, hy + 4, 1, TFT_BLACK); }
  for (int i = 0; i < 4; i++) cv.fillRect(x - 10 + i * 6, gy - 4, 3, 4, rgb(60, 30, 20));
}
void foxDraw(uint32_t now) {
  useSnapshot();
  bool w = isWideScreen();
  int gy = SCR_H - 18;
  setScene(0, gy, SCR_H);
  drawPlace(3, 0, now);
  int fxX = w ? SCR_W - 34 : SCR_W - 30;
  drawFox(fxX, gy, fxState, now);
  for (int i = 0; i < 5; i++) drawSmallAcorn(fxX - 34 + (i % 3) * 7, gy - 3 - (i / 3) * 6, C_NUT);
  int startX = 20, endX = fxX - 50;
  int sx = startX + (int)((endX - startX) * clampf(fxPos / 100.0f, 0, 1));
  setFur(fur);
  bool caught = fxCaughtT != 0;
  drawSquirrel(imax(1, stage), sx, gy, now, caught ? 1 : (fxMoving ? 3 : 0), caught ? 2 : 0, 0, 0);
  cv.fillRect(0, 0, SCR_W, 12, C_MENU);
  char b[30]; snprintf(b, sizeof(b), "Sneak %d%%", imin(100, (int)fxPos));
  textAt(b, 3, 2, 1, C_CREAM);
  drawLives(fxLives, 3);
  uint32_t el = since(now, gT0);
  const char* m = el < 1500 ? (IS_CARDPUTER ? "Hold Space to sneak" : "Hold a button to sneak") :
                  caught ? "Caught! Back you go!" : fxState == 2 ? "FREEZE! Hold still!" : (fxState == 1 || fxState == 3) ? "Ears twitch..." : "Sneak!";
  uint16_t mc = fxState == 2 || caught ? C_RED : (fxState == 1 || fxState == 3) ? C_ORANGE : TFT_GREEN;
  cv.fillRoundRect(SCR_W / 2 - 64, 16, 128, 14, 4, C_MENU);
  textC(m, 19, 1, mc);
}

// ============================================================ 13 MUSKRAT STONE SKIP
int skPhase = 0, skThrow = 1, skTotal = 0, skSkips = 0, skBest = 0;
float skPow = 0, skAng = 0;
uint32_t skT = 0, skPer = 1300;
float skTri(uint32_t t, uint32_t per) { float p = (t % per) / (float)per; return p < 0.5f ? p * 2 : 2 - p * 2; }
void skipInit() {
  static const int tP[5] = {1700, 1400, 1150, 950, 800};
  skPer = tP[gStep()]; skPhase = 0; skThrow = 1; skTotal = 0; skBest = 0; skT = nowMs();
}
void skipUpdate(uint32_t now) {
  uint32_t t = since(now, skT);
  if (skPhase == 0) { skPow = skTri(t, skPer); if (evAp) { skPhase = 1; skT = now; beep(900, 30); } }
  else if (skPhase == 1) { skAng = skTri(t, skPer) * 45; if (evAp) {
      float aErr = clampf(fabsf(skAng - 20) / 25.0f, 0, 1);
      skSkips = (int)(skPow * 9 * (1.0f - aErr) + 0.5f);
      if (skPow > 0.9f && aErr < 0.15f) skSkips += 2;
      skBest = imax(skBest, skSkips); skTotal += skSkips;
      skPhase = 2; skT = now; PLAY(J_SPLASH); } }
  else if (skPhase == 2) { if (t > 900 + (uint32_t)skSkips * 260) { skPhase = 3; skT = now; if (skSkips >= 7) PLAY(J_WIN); else if (skSkips > 0) PLAY(J_REWARD); } }
  else if (skPhase == 3) {
    if (t > 1100) {
      if (skThrow >= 5) { char b[60]; snprintf(b, sizeof(b), "%d skips in 5 throws. Best: %d!", skTotal, skBest);
        gameEnd(skTotal >= 20 ? winTitle() : "Nice throws!", b, skTotal, skTotal / 6, 6 + imin(skTotal / 2, 14)); return; }
      skThrow++; skPhase = 0; skT = now;
    }
  }
}
void skipDraw(uint32_t now) {
  useSnapshot();
  bool w = isWideScreen();
  int rt = w ? 70 : 120;
  setScene(0, rt, SCR_H);
  drawPlace(0, 0, now);
  cv.fillRect(0, rt, SCR_W, SCR_H - rt, T(C_RIVER));
  for (int i = 0; i < 6; i++) cv.drawFastHLine((i * 41 + now / 50) % SCR_W, rt + 6 + (i * 11) % (SCR_H - rt - 8), 8, T(C_RIVERL));
  // the muskrat watches from the water
  int mx = SCR_W - 20, my = rt + 8;
  cv.fillEllipse(mx, my, 8, 5, rgb(90, 65, 45)); cv.fillCircle(mx - 6, my - 3, 4, rgb(90, 65, 45)); cv.fillCircle(mx - 7, my - 4, 1, TFT_BLACK);
  setFur(fur);
  drawSquirrel(imax(1, stage), 22, rt - 1, now, skPhase >= 2 ? 4 : 0, 0, 0, 0);
  if (skPhase == 2) {                                    // the stone skips across
    float tt = since(now, skT) / 1000.0f;
    int hopMs = 260, n = (int)(tt * 1000 / hopMs);
    float f = (tt * 1000 - n * hopMs) / hopMs;
    int sx0 = 34, step = (SCR_W - 60) / 10;
    if (n < skSkips) {
      int x = sx0 + n * step + (int)(f * step), y = rt + 3 - (int)(sinf(f * 3.14f) * (10 - n));
      cv.fillEllipse(x, y, 3, 2, C_ROCK);
      for (int k = 0; k < n; k++) cv.drawEllipse(sx0 + (k + 1) * step, rt + 3, 4 + (int)(tt * 3) % 3, 2, T(C_RIVERL));
    } else {
      int x = sx0 + skSkips * step;
      cv.drawEllipse(x, rt + 4, 3 + (int)(f * 6), 2, TFT_WHITE);
    }
  }
  cv.fillRect(0, 0, SCR_W, 12, C_MENU);
  char b[40]; snprintf(b, sizeof(b), "Throw %d/5  Skips %d", skThrow, skTotal);
  textAt(b, 3, 2, 1, C_CREAM);
  int my2 = w ? 16 : 22;
  if (skPhase == 0) {
    textC("Power!", my2, 1, C_DARK);
    int bw = SCR_W - 40;
    cv.fillRect(20, my2 + 12, bw, 8, TFT_DARKGREY);
    cv.fillRect(20, my2 + 12, (int)(bw * skPow), 8, skPow > 0.9f ? TFT_GREEN : C_ORANGE);
    cv.drawFastVLine(20 + bw * 9 / 10, my2 + 10, 12, TFT_WHITE);
  } else if (skPhase == 1) {
    textC("Angle! Aim low.", my2, 1, C_DARK);
    int cx = SCR_W / 2, cy = my2 + 44, r = 28;
    cv.drawCircle(cx, cy, r, C_DIM);
    float a0 = 20 * 0.01745f;
    cv.drawLine(cx, cy, cx + (int)(cosf(a0) * r), cy - (int)(sinf(a0) * r), TFT_GREEN);
    float a = skAng * 0.01745f;
    cv.drawLine(cx, cy, cx + (int)(cosf(a) * r), cy - (int)(sinf(a) * r), TFT_YELLOW);
    cv.drawLine(cx, cy + 1, cx + (int)(cosf(a) * r), cy + 1 - (int)(sinf(a) * r), TFT_YELLOW);
  } else if (skPhase == 3) {
    snprintf(b, sizeof(b), skSkips == 0 ? "Plunk!" : "%d skips!", skSkips);
    textC(b, my2 + 6, 2, skSkips >= 7 ? C_GOLD : C_DARK);
  }
  if (skPhase <= 1) gameHelp(DEV("Enter: stop it!", "FRONT: stop it!"));
}

// ============================================================ 15 SPRING PEEPER CHORUS
// Peeps slide toward the lily pad. Press on the beat.
int pcN = 20, pcIdx = 0, pcScore = 0, pcLastJ = -1, pcHits = 0;
uint32_t pcBeat = 600, pcStart = 0, pcJudgeT = 0;
uint8_t pcGap[24];
int32_t pcNoteT(int i) { int k = 0; for (int j = 0; j < i; j++) k += 1 + pcGap[j]; return (int32_t)(k * pcBeat); }
void peeperInit() {
  static const int tB[5] = {720, 620, 520, 450, 390};
  pcBeat = tB[gStep()];
  for (int i = 0; i < 24; i++) pcGap[i] = (gStep() >= 2 && rnd(100) < 25) ? 1 : 0;
  pcIdx = 0; pcScore = 0; pcHits = 0; pcLastJ = -1; pcStart = nowMs() + 3600; pcJudgeT = 0;   // a little longer: what a spring peeper is (12/14)
}
void peeperUpdate(uint32_t now) {
  if ((int32_t)(now - pcStart) < -200) return;
  int32_t t = (int32_t)(now - pcStart);
  while (pcIdx < pcN && t - pcNoteT(pcIdx) > 170) { pcIdx++; pcLastJ = 0; pcJudgeT = now; }   // too late: a miss
  if (evAp) {
    if (pcIdx < pcN) {
      int32_t d = abs(t - pcNoteT(pcIdx));
      if (d <= 70) { pcScore += 2; pcHits++; pcLastJ = 2; pcIdx++; beep(2600, 40); }
      else if (d <= 150) { pcScore += 1; pcHits++; pcLastJ = 1; pcIdx++; beep(2200, 40); }
      else { pcLastJ = 0; beep(400, 30); }
      pcJudgeT = now;
    }
  }
  if (pcIdx >= pcN && t > pcNoteT(pcN - 1) + 800) {
    char b[60]; snprintf(b, sizeof(b), "Sang %d of %d peeps on the beat!", pcHits, pcN);
    gameEnd(pcScore >= 28 ? winTitle() : "Nice singing!", b, pcScore, pcScore / 8, 6 + pcScore / 3);
  }
}
void drawPeeper(int x, int y, bool sing) {               // a spring peeper: a tiny tan tree frog with a dark X on its back
  uint16_t sk = rgb(186, 142, 88), dk = rgb(96, 62, 34), lg = rgb(160, 118, 70);
  cv.fillEllipse(x - 7, y + 2, 3, 3, lg); cv.fillEllipse(x + 7, y + 2, 3, 3, lg);              // folded back legs
  cv.drawFastHLine(x - 10, y + 5, 5, dk); cv.drawFastHLine(x + 6, y + 5, 5, dk);              // long toes
  cv.drawLine(x - 3, y + 2, x - 5, y + 5, dk); cv.drawLine(x + 3, y + 2, x + 5, y + 5, dk);   // front legs
  cv.fillEllipse(x, y, 6, 4, sk);                                                               // body
  cv.drawLine(x - 3, y - 2, x + 3, y + 2, dk); cv.drawLine(x + 3, y - 2, x - 3, y + 2, dk);   // the X on its back
  cv.fillCircle(x - 3, y - 4, 2, sk); cv.fillCircle(x + 3, y - 4, 2, sk);                     // eyes on top
  cv.drawPixel(x - 3, y - 4, TFT_BLACK); cv.drawPixel(x - 2, y - 4, TFT_BLACK); cv.drawPixel(x + 3, y - 4, TFT_BLACK); cv.drawPixel(x + 4, y - 4, TFT_BLACK);
  if (sing) { cv.fillCircle(x, y + 5, 4, rgb(245, 225, 175)); cv.drawCircle(x, y + 5, 4, dk); }   // the singing throat bubble
}
void peeperDraw(uint32_t now) {
  useSnapshot();
  bool w = isWideScreen();
  cv.fillScreen(T(rgb(30, 70, 60)));
  for (int i = 0; i < 10; i++) cv.drawFastHLine((i * 53 + now / 60) % SCR_W, 20 + (i * 17) % (SCR_H - 30), 10, T(rgb(60, 110, 100)));
  int ly = w ? SCR_H / 2 + 6 : SCR_H / 2;
  int hitX = 26;
  cv.fillEllipse(hitX, ly, 14, 6, rgb(70, 140, 60)); cv.fillTriangle(hitX, ly, hitX + 14, ly - 3, hitX + 14, ly + 3, T(rgb(30, 70, 60)));  // lily pad
  int32_t t = (int32_t)(now - pcStart);
  float pxPerMs = (SCR_W - hitX - 10) / (float)(pcBeat * 3);
  for (int i = pcIdx; i < pcN; i++) {
    int32_t dt = pcNoteT(i) - t;
    int x = hitX + (int)(dt * pxPerMs);
    if (x > SCR_W + 10) break;
    drawPeeper(x, ly, false);
  }
  bool judge = pcJudgeT && since(now, pcJudgeT) < 300;
  drawPeeper(hitX, ly - 14, judge && pcLastJ > 0);
  cv.drawCircle(hitX, ly, 9, TFT_YELLOW);
  if (judge) { const char* m = pcLastJ == 2 ? "Perfect!" : pcLastJ == 1 ? "Good!" : "Miss"; textCX(m, hitX + 40, ly - 26, 1, pcLastJ ? TFT_YELLOW : C_ORANGE); }
  cv.fillRect(0, 0, SCR_W, 12, C_MENU);
  char b[40]; snprintf(b, sizeof(b), "Peeps %d/%d  Score %d", imin(pcIdx, pcN), pcN, pcScore);
  textAt(b, 3, 2, 1, C_CREAM);
  if (t < -1700) {                                        // first: what is a spring peeper?
    drawWrap("Spring peepers are tiny frogs. In spring they sing peep-peep!", SCR_W / 2, w ? 22 : 30, 1, C_CREAM, SCR_W - 16);
    drawPeeper(SCR_W / 2, ly + 22, (now / 400) % 2);
  } else if (t < 0) textC("Peep on the lily pad!", ly + 20, 1, C_CREAM);
  gameHelp(DEV("Enter: peep!", "FRONT: peep!"));
}

// ============================================================ 16 HAZELNUT'S SNOWBALL FIGHT (winter)
int sbLane = 1, sbHits = 0, sbDodged = 0, sbTag = 0, sbTarget = 1, sbPhase = 0, sbThrown = 0;
uint32_t sbT = 0, sbFly = 900, sbHitT = 0, sbTagT = 0;
bool sbMyBall = false;
uint32_t sbMyT = 0;
int sbMyLane = 1, sbHazLane = 1;
bool sbCanThrow() { return ageTier() >= 2; }
void snowInit() {
  static const int FLY_MS[5] = {1300, 1100, 900, 760, 650};
  sbFly = FLY_MS[gStep()]; sbLane = 1; sbHits = 0; sbDodged = 0; sbTag = 0; sbPhase = 0; sbThrown = 0; sbHitT = 0; sbTagT = 0;
  sbMyBall = false; sbHazLane = 1; sbT = nowMs() + 1800;
}
int sbLaneX(int l) { return SCR_W / 6 + l * SCR_W / 3; }
void snowUpdate(uint32_t now) {
  uint32_t el = since(now, gT0);
  tiltBaselineTick(now);
  bool left = IS_CARDPUTER ? evLeft : evAp, right = IS_CARDPUTER ? evRight : evBp;
  if (left && sbLane > 0) { sbLane--; beep(800, 10); }
  if (right && sbLane < 2) { sbLane++; beep(800, 10); }
  if (tiltCal && !IS_CARDPUTER && el > 700) { float tv = tiltValue(); int want = tv < -0.35f ? 0 : tv > 0.35f ? 2 : 1; if (!M5.BtnA.isPressed() && !M5.BtnB.isPressed()) sbLane = want; }
  if (el > 32000 || sbHits >= 3) {
    int sc = sbDodged + sbTag * 3;
    char b[70];
    if (sbHits >= 3) snprintf(b, sizeof(b), "Snowed! Dodged %d, tagged Hazelnut %d.", sbDodged, sbTag);
    else snprintf(b, sizeof(b), "You lasted! Dodged %d, tagged Hazelnut %d.", sbDodged, sbTag);
    gameEnd(sbHits < 3 ? winTitle() : "Brrr! Good fight!", b, sc, sc / 5, 8 + imin(sc, 14));
    return;
  }
  if ((int32_t)(now - sbT) < 0) return;
  if (sbPhase == 0) {                                   // Hazelnut winds up, aiming at you
    sbTarget = (rnd(100) < 70) ? sbLane : (int)rnd(3); sbHazLane = sbTarget; sbPhase = 1; sbT = now;
  } else if (sbPhase == 1) {
    if (since(now, sbT) > 350) { sbPhase = 2; sbT = now; beep(500, 20); }
  } else if (sbPhase == 2) {                            // the snowball flies
    if (since(now, sbT) >= sbFly) {
      if (sbLane == sbTarget) { sbHits++; sbHitT = now; PLAY(J_SPLASH); } else { sbDodged++; beep(1400, 30); }
      sbThrown++;
      if (sbThrown % 3 == 0) { sbPhase = 3; sbT = now; }          // reload time
      else { sbPhase = 0; sbT = now + 250 + rnd(400); }
    }
  } else if (sbPhase == 3) {                            // Hazelnut packs more snowballs
    if (sbCanThrow() && !sbMyBall && (shaken || (IS_CARDPUTER && evAp))) { sbMyBall = true; sbMyT = now; sbMyLane = sbLane; beep(1200, 30); }
    if (since(now, sbT) > 1800) { sbPhase = 0; sbT = now + 200; }
  }
  if (sbMyBall && since(now, sbMyT) > 600) {
    sbMyBall = false;
    if (sbMyLane == sbHazLane) { sbTag++; sbTagT = now; PLAY(J_REWARD); } else beep(400, 30);
  }
}
void drawBigHazelnut(int x, int gy, uint32_t t, bool packing) {
  uint16_t r1 = rgb(200, 80, 35), r2 = rgb(230, 110, 50);
  cv.fillEllipse(x + 12, gy - 16, 9, 14, r1);                                   // tail
  cv.fillEllipse(x, gy - 9, 9, 10, r2);
  cv.fillCircle(x, gy - 22, 8, r2);
  cv.fillRect(x - 3, gy - 17, 6, 3, rgb(240, 235, 225));                         // white chin
  for (int i = -5; i <= 5; i += 10) for (int k = 0; k < 3; k++) cv.drawLine(x + i, gy - 28, x + i + (i > 0 ? k : -k), gy - 36 - k, r1);   // spiky ear tufts
  cv.fillCircle(x - 3, gy - 23, 1, TFT_BLACK); cv.fillCircle(x + 3, gy - 23, 1, TFT_BLACK);
  if (packing) cv.fillCircle(x - 10, gy - 8 - (int)((t / 150) % 2) * 2, 4, TFT_WHITE);
}
void snowDraw(uint32_t now) {
  useSnapshot();
  bool w = isWideScreen();
  int horizon = w ? 40 : 60;
  cv.fillScreen(skyColor());
  cv.fillRect(0, horizon, SCR_W, SCR_H - horizon, C_SNOW);
  drawSnowman(14, horizon + 12);           // a snowman at the side
  drawTree(1, SCR_W - 10, horizon + 6, 40);
  int hx = sbLaneX(sbHazLane), hy = horizon + 10;
  uint32_t elI = since(now, gT0);
  if (elI < 1800) {                                       // Squirrel Hunter XP rides up; Hazelnut hops out of the basket
    int stopX = SCR_W / 4;
    int bxk = elI < 800 ? -40 + (int)((stopX + 40) * elI / 800.0f) : elI < 1300 ? stopX : stopX - (int)((elI - 1300) * (stopX + 60) / 500.0f);
    int bdir = elI < 1300 ? 1 : -1;
    drawShxpBike(bxk, hy + 2, bdir, 1, 2, elI < 800 ? 1 : 0, now);
    if (elI >= 800) {
      float f = clampf((elI - 800) / 500.0f, 0, 1);
      int hx0 = stopX + 22, hy0 = hy - 26;
      if (f < 1) drawHazelnut(hx0 + (int)((hx - hx0) * f), hy0 + (int)((hy - hy0) * f) - (int)(sinf(f * 3.14f) * 22));
      else drawBigHazelnut(hx, hy, now, false);
    }
  } else drawBigHazelnut(hx, hy, now, sbPhase == 3);
  if (sbTagT && since(now, sbTagT) < 500) { cv.fillCircle(hx, hy - 20, 6, TFT_WHITE); drawSparkle(hx + 10, hy - 30, 3, TFT_YELLOW); }
  int py = SCR_H - 10;
  if (sbPhase == 2) {
    float f = clampf(since(now, sbT) / (float)sbFly, 0, 1);
    int tx = sbLaneX(sbTarget);
    int x = hx + (int)((tx - hx) * f), y = hy - 20 + (int)((py - 20 - (hy - 20)) * f) - (int)(sinf(f * 3.14f) * 20);
    uint16_t sbBlue = rgb(40, 60, 140);                          // 12/14: easy to see against the snow
    cv.fillEllipse(tx, SCR_H - 15, 4 + (int)(f * 7), 2 + (int)(f * 2), rgb(80, 100, 160));   // dark shadow grows where it lands (above the help bar)
    int r = 3 + (int)(f * 5);
    int bx = x - (int)((tx - hx) * 0.06f), by = y - 6;                                // two little puffs behind it
    cv.fillCircle(bx, by, 1, rgb(150, 170, 210)); cv.fillCircle(bx - (int)((tx - hx) * 0.05f), by - 5, 1, rgb(180, 195, 225));
    cv.fillCircle(x, y, r + 2, sbBlue);                                               // thick dark edge
    cv.fillCircle(x, y, r, rgb(205, 222, 245));                                       // icy blue, not snow-white
    cv.fillCircle(x - r / 3, y - r / 3, imax(1, r / 3), TFT_WHITE);                   // shine
  }
  if (sbMyBall) {
    float f = clampf(since(now, sbMyT) / 600.0f, 0, 1);
    int sx = sbLaneX(sbMyLane);
    { int r = 6 - (int)(f * 4), yy = py - 30 - (int)((py - 30 - hy + 20) * f); cv.fillCircle(sx, yy, r + 2, rgb(40, 60, 140)); cv.fillCircle(sx, yy, r, rgb(205, 222, 245)); }
  }
  setFur(fur);
  bool hit = sbHitT && since(now, sbHitT) < 500;
  drawSquirrel(imax(1, stage), sbLaneX(sbLane), py, now, hit ? 1 : 3, hit ? 2 : 0, 0, 0);
  if (hit) cv.fillCircle(sbLaneX(sbLane), py - 30, 7, TFT_WHITE);
  cv.fillRect(0, 0, SCR_W, 12, C_MENU);
  char b[40]; snprintf(b, sizeof(b), "Dodged %d  Tags %d", sbDodged, sbTag);
  textAt(b, 3, 2, 1, C_CREAM);
  drawLives(3 - sbHits, 3);
  uint32_t el = since(now, gT0);
  if (el < 1800) textC("Dodge the snowballs!", horizon + 30, 1, C_DARK);
  else drawTimeBar(32000 - imin(el, 32000), 30000, 13);
  if (sbPhase == 3 && sbCanThrow()) textC(DEV("Space: throw back!", "Shake: throw back!"), horizon + 26, 1, C_RED);
  gameHelp(DEV("\x1B\x1A move", tiltCal ? "Tilt or FRONT/SIDE" : "FRONT left SIDE right"));
}

// ============================================================ GAMES: RIVER, HILL & SKY
// ================== BEGIN Black River Dash (inlined from BlackRiverDash.h) ==================
// ============================================================================
//  BLACK RIVER DASH  (inside Squirrelgotchi Beta 3)
//  By Squirrel Hunter XP.  Kept in its own file so it stays separate.
//
//  The endless runner from "Nutty's Black River Dash", built into the pet game:
//    - color style only (no Classic / Retro here)
//    - the runner wears YOUR squirrel's fur color
//    - one run per game: it ends at the first bonk, then the pet game pays nuts
//
//  StickS3:   FRONT = jump (hold for higher)   SIDE = duck (SIDE in the air = drop fast)
//  Cardputer: Space / ; / W / Enter = jump    . / S = duck
//  Pause:     A+B (StickS3) or the top button (Cardputer), same as every game.
//  It always plays wide (240 x 135).
// ============================================================================

#include <math.h>

namespace brd {

static constexpr int   W = 240, H = 135;
static constexpr int   GROUND_Y   = 120;
static constexpr int   PX         = 2;
static constexpr int   NUT_X      = 26;
static constexpr float GRAVITY     = 1500.f;
static constexpr float JUMP_V      = 470.f;
static constexpr float JUMP_CUT    = 250.f;
static constexpr float FAST_FALL_G = 2.6f;
static constexpr float START_SPEED = 120.f;
static constexpr float MAX_SPEED   = 260.f;
static constexpr float SPEED_RAMP  = 0.10f;
static constexpr uint32_t JUMP_BUFFER_MS = 110;
static constexpr int   NIGHT_CYCLE = 900;
static constexpr int   NIGHT_START = 600;

struct Art { const char* const* rows; uint8_t w, h; };

static const char* const NUT_RUN1_R[] = {
  "...ttt............", "..ttttt...........", ".tttttt.......d...", ".ttt.ttt.....ood..",
  "tttt..tt....ooooo.", "ttt....t...oooeooo", "ttt.......ooooooon", "ttt......oooolloo.",
  ".ttt...ooooollo...", ".tttttoooooolll...", "..ttttoooooooll...", "....oooo...ooo....",
  "...oo.........oo..", "..oo...........o..",
};
static const char* const NUT_RUN2_R[] = {
  "...ttt............", "..ttttt...........", ".tttttt.......d...", ".ttt.ttt.....ood..",
  "tttt..tt....ooooo.", "ttt....t...oooeooo", "ttt.......ooooooon", "ttt......oooolloo.",
  ".ttt...ooooollo...", ".tttttoooooolll...", "..ttttoooooooll...", ".....oooooooo.....",
  "......oo..oo......", ".....oo....oo.....",
};
static const char* const NUT_DUCK1_R[] = {
  "tt................", "ttt.........d.....", "tttt.......oood...", ".tttt....ooooooo..",
  "..tttooooooooeooo.", "...ttoooolllooooon", "....ooooollllo....", "...oo.oo....oo.o..",
  "..o....o.....o..o.",
};
static const char* const NUT_DUCK2_R[] = {
  "tt................", "ttt.........d.....", "tttt.......oood...", ".tttt....ooooooo..",
  "..tttooooooooeooo.", "...ttoooolllooooon", "....ooooollllo....", ".....oo.oo.oo.....",
  "....oo...oo.oo....",
};
static const char* const CHIP_ART[] = {
  "..cc......", ".cccc.....", "cecccc....", "ncccscc...", ".llcscscc.", ".llcscsccc",
  ".llccsccc.", "..ccccc...", ".cc...cc..",
};
static const char* const ROCK_ART[] = {
  "...rrrr...", "..rhhrrrr.", ".rhrrrrrrr", ".rrrrrrrkr", "rrrrrrrkkr", "rrrrrrkkkr", "kkkkkkkkkk",
};
static const char* const LOG_ART[] = {
  ".bbbbbbbbbbbbgg.", "bwwwbwwwwbwwgwwg", "bwwwwwwbwwwwgwgg", "bwwbwwwwwwbwgwwg",
  "bwwwwwbwwwwwgwwg", ".bbbbbbbbbbbbgg.",
};
static const char* const BIRD_UP[] = {
  ".......fff......", "......ffff......", ".....fffff......", "..ff.ffff.......",
  ".fefffffffff....", "yffffwwwwwffffff", "...fffffffff..ff", "................",
};
static const char* const BIRD_DN[] = {
  "................", "................", "................", "..ff............",
  ".fefffffffff....", "yffffwwwwwffffff", "...ffffwwwwff.ff", "......fffff.....",
};
static const char* const LEAF_ART[] = {
  "....LLLL......", "..LLLGLLLLL...", ".LLGLLLLGLLL..", "LLLLLLGLLLLGLL",
  ".LLGLLLLLGLLL.", "..LLLLGLLLL...", "....LL..LL....",
};
static const Art A_RUN1  = { NUT_RUN1_R, 18, 14 };
static const Art A_RUN2  = { NUT_RUN2_R, 18, 14 };
static const Art A_DUCK1 = { NUT_DUCK1_R, 18, 9 };
static const Art A_DUCK2 = { NUT_DUCK2_R, 18, 9 };
static const Art A_CHIP  = { CHIP_ART, 10, 9 };
static const Art A_ROCK  = { ROCK_ART, 10, 7 };
static const Art A_LOG   = { LOG_ART, 16, 6 };
static const Art A_BUP   = { BIRD_UP, 16, 8 };
static const Art A_BDN   = { BIRD_DN, 16, 8 };
static const Art A_LEAF  = { LEAF_ART, 14, 7 };

enum Role : uint8_t {
  R_SKY, R_CLOUD, R_CLOUD_EDGE, R_HILL, R_TREE, R_RIVER, R_RIVER_HI,
  R_GRASS, R_GRASS_DK, R_TRAIL, R_TRAIL_DOT, R_INK, R_TEXT, R_PANEL,
  R_FUR, R_TAIL, R_BELLY, R_EYE, R_NOSE, R_EAR,
  R_GRAY_FUR, R_GRAY_TAIL,
  R_CHIP, R_CHIP_STRIPE, R_CHIP_BELLY,
  R_ROCK, R_ROCK_HI, R_ROCK_DK,
  R_WOOD, R_BARK, R_RING,
  R_HAWK, R_HAWK_WING, R_BEAK, R_CROW,
  R_LEAF, R_LEAF_DK, R_STEM, R_BURROW,
  R_FIREFLY, R_MOON, R_STAR, R_OUTLINE,
  R_COUNT
};
struct RGB { uint8_t r, g, b; };
static const RGB BASE[R_COUNT] = {
  {110,185,235}, {255,255,255}, {200,220,235}, {110,150,140}, { 60,110, 85},
  { 40, 95,150}, {190,225,250},
  { 66,122, 58}, { 44, 90, 40}, {108, 78, 52}, { 78, 56, 36}, { 70, 70, 70},
  { 30, 30, 30}, {250,245,230},
  {200,105, 40}, {230,140, 60}, {245,225,190}, { 15, 15, 15}, { 60, 30, 20}, {120, 55, 25},
  {155,155,165}, {200,200,208},
  {215,145, 75}, { 55, 30, 15}, {250,225,185},
  {170,170,178}, {225,225,230}, {110,110,118},
  {225,180,115}, { 95, 55, 25}, {250,220,160},
  {150, 90, 45}, {235,205,165}, {240,190, 40}, { 35, 35, 45},
  {240,160, 40}, {200, 85, 25}, { 85, 50, 25}, { 90, 60, 35},
  {255,240,120}, {245,240,215}, {230,230,255}, { 22, 16, 12},
};
// The runner's fur: orange (red squirrel), grey, black, like the pet.
static const RGB FUR_RGB[3][3] = {
  {{200,105, 40}, {230,140, 60}, {120, 55, 25}},
  {{152,152,158}, {190,190,196}, { 96, 96,104}},
  {{ 74, 70, 76}, {110,106,114}, { 40, 38, 44}},
};
static const RGB SKY_DAY{110,185,235}, SKY_DUSK{235,150,100}, SKY_NIGHT{18,22,55};
static const RGB NIGHT_TINT{12,16,45};

enum ObType : uint8_t { OB_ROCK, OB_ROCK2, OB_LOG, OB_CHIP, OB_BRANCH, OB_HAWK, OB_CROW, OB_RIVAL };
struct Ob { bool on; ObType type; float x, y; uint8_t w, h; float vx; float phase; };
struct Box { int x0, y0, x1, y1; };
enum Skin : uint8_t { SK_NUTTY, SK_RIVAL, SK_CHIP, SK_ROCK, SK_LOG, SK_HAWK, SK_CROW, SK_LEAF };

static uint16_t pal[R_COUNT];
static int furIdx = 0;
static inline uint16_t to565(RGB c) { return (uint16_t)(((c.r & 0xF8) << 8) | ((c.g & 0xFC) << 3) | (c.b >> 3)); }
static inline RGB mix(RGB a, RGB b, float t) {
  if (t < 0) t = 0; if (t > 1) t = 1;
  return { (uint8_t)(a.r + (int)((b.r - a.r) * t)), (uint8_t)(a.g + (int)((b.g - a.g) * t)), (uint8_t)(a.b + (int)((b.b - a.b) * t)) };
}

static constexpr int MAX_OBS = 6;
static Ob obs[MAX_OBS];
static float scroll = 0, cloudScroll = 0, scoreF = 0, speed = START_SPEED, distSinceSpawn = 0, nextGap = 200;
static uint32_t score = 0, lastMilestone = 0;
static float ny = 0, vy = 0;
static bool onGround = true, ducking = false, jumpQueued = false, bonked = false;
static uint32_t jumpQueuedAt = 0, bonkAt = 0;
static float nightT = 0, blinkT = 0;
static bool jumpPress = false, jumpHeld = false, duckPress = false, duckHeld = false;

static inline uint32_t hash32(int32_t n) { uint32_t x = (uint32_t)n * 2654435761u; x ^= x >> 15; x *= 2246822519u; x ^= x >> 13; return x; }
static inline float frand() { return (float)(rnd(10000)) / 10000.f; }

static int roleFor(Skin s, char c) {
  if (c == 'e') return R_EYE;
  if (c == 'n') return R_NOSE;
  switch (s) {
    case SK_NUTTY: return c == 'o' ? R_FUR : c == 't' ? R_TAIL : c == 'l' ? R_BELLY : c == 'd' ? R_EAR : -1;
    case SK_RIVAL: return c == 'o' ? R_GRAY_FUR : c == 't' ? R_GRAY_TAIL : c == 'l' ? R_BELLY : c == 'd' ? R_GRAY_FUR : -1;
    case SK_CHIP:  return c == 'c' ? R_CHIP : c == 's' ? R_CHIP_STRIPE : c == 'l' ? R_CHIP_BELLY : -1;
    case SK_ROCK:  return c == 'r' ? R_ROCK : c == 'h' ? R_ROCK_HI : c == 'k' ? R_ROCK_DK : -1;
    case SK_LOG:   return c == 'w' ? R_WOOD : c == 'b' ? R_BARK : c == 'g' ? R_RING : -1;
    case SK_HAWK:  return c == 'f' ? R_HAWK : c == 'w' ? R_HAWK_WING : c == 'y' ? R_BEAK : -1;
    case SK_CROW:  return c == 'f' ? R_CROW : c == 'w' ? R_CROW : c == 'y' ? R_INK : -1;
    case SK_LEAF:  return c == 'L' ? R_LEAF : c == 'G' ? R_LEAF_DK : -1;
  }
  return -1;
}
static void drawArt(const Art& a, int x, int y, Skin s, bool flip = false) {
  for (int pass = 0; pass < 2; pass++)
    for (int r = 0; r < a.h; r++) {
      const char* row = a.rows[r];
      for (int c = 0; c < a.w; c++) {
        char ch = row[c];
        if (ch == '.') continue;
        int role = roleFor(s, ch);
        if (role < 0) continue;
        int px = x + (flip ? (a.w - 1 - c) : c) * PX, py = y + r * PX;
        if (pass == 0) cv.fillRect(px - 1, py - 1, PX + 2, PX + 2, pal[R_OUTLINE]);
        else           cv.fillRect(px, py, PX, PX, pal[role]);
      }
    }
}
static void buildPalette() {
  float t = nightT;
  for (int i = 0; i < R_COUNT; i++) {
    RGB c = BASE[i];
    if (i == R_FUR) c = FUR_RGB[furIdx][0];
    else if (i == R_TAIL) c = FUR_RGB[furIdx][1];
    else if (i == R_EAR) c = FUR_RGB[furIdx][2];
    if (i == R_SKY) c = (t < 0.5f) ? mix(SKY_DAY, SKY_DUSK, t * 2) : mix(SKY_DUSK, SKY_NIGHT, (t - 0.5f) * 2);
    else if (i == R_TEXT) c = mix(BASE[i], RGB{235, 235, 245}, t);
    else if (i == R_FIREFLY || i == R_MOON || i == R_STAR || i == R_OUTLINE) { }
    else if (i == R_CROW) c = mix(c, RGB{70, 70, 90}, t);
    else { float k = (i >= R_FUR && i <= R_BURROW) ? 0.22f : 0.55f; c = mix(c, NIGHT_TINT, k * t); }
    pal[i] = to565(c);
  }
}
static float chipPop(const Ob& o) {
  float p = fmodf(o.phase, 1.f);
  if (p < 0.15f) return p / 0.15f;
  if (p < 0.60f) return 1.f;
  if (p < 0.75f) return 1.f - (p - 0.60f) / 0.15f;
  return 0.f;
}
static Box obBox(const Ob& o) {
  int x = (int)o.x, y = (int)o.y;
  switch (o.type) {
    case OB_ROCK:   return { x + 3, y + 3, x + 17, GROUND_Y };
    case OB_ROCK2:  return { x + 3, y + 3, x + 35, GROUND_Y };
    case OB_LOG:    return { x + 2, y + 3, x + 30, GROUND_Y };
    case OB_CHIP: { float pop = chipPop(o); if (pop < 0.45f) return { 0, 0, -1, -1 };
                    int top = GROUND_Y - (int)(18 * pop); return { x + 4, top + 3, x + 16, GROUND_Y }; }
    case OB_BRANCH: return { x + 4, 0, x + 24, 103 };
    case OB_HAWK:
    case OB_CROW:   return { x + 3, y + 6, x + 29, y + 12 };
    case OB_RIVAL:  return { x + 4, y + 8, x + 28, GROUND_Y - 2 };
  }
  return { 0, 0, -1, -1 };
}
static Box nuttyBox() {
  int bottom = GROUND_Y + (int)ny;
  if (ducking) return { NUT_X + 8, bottom - 14, NUT_X + 34, bottom - 1 };
  return { NUT_X + 10, bottom - 22, NUT_X + 34, bottom - 2 };
}
static inline bool overlap(const Box& a, const Box& b) {
  if (a.x1 < a.x0 || b.x1 < b.x0) return false;
  return a.x0 < b.x1 && b.x0 < a.x1 && a.y0 < b.y1 && b.y0 < a.y1;
}
static void spawnObstacle() {
  int slot = -1;
  for (int i = 0; i < MAX_OBS; i++) if (!obs[i].on) { slot = i; break; }
  if (slot < 0) return;
  ObType opts[8]; int wts[8]; int n = 0, total = 0;
  auto add = [&](ObType t, int w) { opts[n] = t; wts[n] = w; total += w; n++; };
  add(OB_ROCK, 5); add(OB_LOG, 3);
  if (score > 80)  add(OB_CHIP, 3);
  if (score > 120) add(OB_BRANCH, 3);
  if (score > 150) add(OB_ROCK2, 3);
  if (score > 200) add(OB_HAWK, 3);
  if (score > 260) add(OB_CROW, 2);
  if (score > 350) add(OB_RIVAL, 2);
  int pick = (int)rnd(total), k = 0;
  while (pick >= wts[k]) { pick -= wts[k]; k++; }
  Ob& o = obs[slot];
  o = Ob{ true, opts[k], (float)(W + 4), 0, 0, 0, 0, 0 };
  switch (o.type) {
    case OB_ROCK:   o.w = 20; o.h = 14; o.y = GROUND_Y - 14; break;
    case OB_ROCK2:  o.w = 38; o.h = 14; o.y = GROUND_Y - 14; break;
    case OB_LOG:    o.w = 32; o.h = 12; o.y = GROUND_Y - 12; break;
    case OB_CHIP:   o.w = 20; o.h = 18; o.y = GROUND_Y - 18; o.phase = frand(); break;
    case OB_BRANCH: o.w = 28; o.h = 104; o.y = 0; break;
    case OB_HAWK:
    case OB_CROW: { static const int LEVEL_Y[3] = { 104, 91, 74 };
                    int lvl = (int)rnd(score > 300 ? 3 : 2);
                    o.w = 32; o.h = 16; o.y = LEVEL_Y[lvl]; o.vx = (o.type == OB_HAWK) ? 45.f : 18.f; o.phase = frand(); break; }
    case OB_RIVAL:  o.w = 36; o.h = 28; o.y = GROUND_Y - 28; o.vx = 70.f; break;
  }
  distSinceSpawn = 0;
  nextGap = o.w + 110 + speed * 0.55f + (int)rnd(70 + (int)(speed * 0.35f)) + o.vx * 0.7f;
}
static void cloud(int x, int y) {
  cv.drawRoundRect(x, y + 4, 30, 9, 4, pal[R_CLOUD_EDGE]);
  cv.drawRoundRect(x + 8, y, 14, 9, 4, pal[R_CLOUD_EDGE]);
  cv.fillRoundRect(x + 1, y + 5, 28, 7, 3, pal[R_CLOUD]);
  cv.fillRoundRect(x + 9, y + 1, 12, 7, 3, pal[R_CLOUD]);
}
static inline int ridgeY(float x) { return 62 + (int)(7.f * sinf(x * 0.021f) + 4.f * sinf(x * 0.057f + 1.3f)); }
static void drawBackground(uint32_t now) {
  cv.fillScreen(pal[R_SKY]);
  if (nightT > 0.5f) {
    for (int i = 0; i < 16; i++) { uint32_t h = hash32(i + 500); if (((now / 400) + h) % 7 == 0) continue; cv.drawPixel(h % W, (h >> 10) % 52, pal[R_STAR]); }
    cv.fillCircle(206, 18, 7, pal[R_MOON]); cv.fillCircle(210, 15, 6, pal[R_SKY]);
  }
  for (int i = 0; i < 4; i++) {
    uint32_t h = hash32(i + 77);
    float x = fmodf((float)(h % 320) - cloudScroll, 320.f); if (x < 0) x += 320.f;
    cloud((int)x - 40, 8 + (h >> 9) % 30);
  }
  float hOff = scroll * 0.15f;
  for (int x = 0; x < W; x += 2) { int y = ridgeY(x + hOff); cv.fillRect(x, y, 2, 84 - y, pal[R_HILL]); }
  float tOff = scroll * 0.3f;
  int first = (int)floorf(tOff / 20.f);
  for (int i = first; i < first + 14; i++) {
    uint32_t h = hash32(i); if (h % 5 == 0) continue;
    int x = i * 20 - (int)tOff + (int)(h >> 8) % 8, th = 10 + (h >> 4) % 14;
    cv.fillTriangle(x, 84 - th, x - 6, 84, x + 6, 84, pal[R_TREE]);
  }
  float rOff = scroll * 0.5f;
  cv.fillRect(0, 84, W, 18, pal[R_RIVER]);
  first = (int)floorf(rOff / 12.f);
  for (int i = first; i < first + 22; i++) {
    uint32_t h = hash32(i + 999); if (((now / 180) + h) % 4 == 0) continue;
    cv.drawFastHLine(i * 12 - (int)rOff, 87 + h % 13, 3 + (h >> 6) % 4, pal[R_RIVER_HI]);
  }
  float gOff = scroll * 0.8f;
  cv.fillRect(0, 102, W, 18, pal[R_GRASS]);
  first = (int)floorf(gOff / 9.f);
  for (int i = first; i < first + 28; i++) {
    uint32_t h = hash32(i + 3000);
    int x = i * 9 - (int)gOff, y = 106 + h % 11;
    cv.drawLine(x, y, x - 1, y - 3, pal[R_GRASS_DK]); cv.drawLine(x, y, x + 2, y - 3, pal[R_GRASS_DK]);
  }
  cv.fillRect(0, GROUND_Y, W, H - GROUND_Y, pal[R_TRAIL]);
  cv.drawFastHLine(0, GROUND_Y, W, pal[R_TRAIL_DOT]);
  first = (int)floorf(scroll / 7.f);
  for (int i = first; i < first + 36; i++) { uint32_t h = hash32(i + 7000); cv.fillRect(i * 7 - (int)scroll, 123 + h % 10, 1 + (h >> 5) % 3, 1, pal[R_TRAIL_DOT]); }
  if (nightT > 0.6f) {
    float ts = now / 1000.f;
    for (int i = 0; i < 7; i++) {
      uint32_t h = hash32(i + 4242); if (((now / 130) + h) % 10 >= 6) continue;
      float fx = fmodf((float)(h % W) + ts * (8 + h % 9), (float)W), fy = 92 + 12 * sinf(ts * 1.3f + i * 1.7f);
      cv.fillRect((int)fx, (int)fy, 2, 2, pal[R_FIREFLY]);
    }
  }
}
static void drawObstacle(const Ob& o) {
  int x = (int)o.x, y = (int)o.y;
  switch (o.type) {
    case OB_ROCK:  drawArt(A_ROCK, x, y, SK_ROCK); break;
    case OB_ROCK2: drawArt(A_ROCK, x, y, SK_ROCK); drawArt(A_ROCK, x + 18, y, SK_ROCK, true); break;
    case OB_LOG:   drawArt(A_LOG, x, y, SK_LOG); break;
    case OB_CHIP: { float pop = chipPop(o); int top = GROUND_Y - (int)(18 * pop);
                    cv.setClipRect(0, 0, W, GROUND_Y); drawArt(A_CHIP, x, top, SK_CHIP); cv.clearClipRect();
                    cv.fillEllipse(x + 10, GROUND_Y, 12, 3, pal[R_OUTLINE]); cv.fillEllipse(x + 10, GROUND_Y, 10, 2, pal[R_BURROW]); break; }
    case OB_BRANCH:
      cv.fillRect(x + 11, 0, 6, 93, pal[R_OUTLINE]);
      cv.drawLine(x + 14, 31, x + 4, 23, pal[R_OUTLINE]); cv.drawLine(x + 14, 56, x + 24, 48, pal[R_OUTLINE]);
      cv.fillRect(x + 12, 0, 4, 92, pal[R_STEM]);
      cv.drawLine(x + 14, 30, x + 4, 22, pal[R_STEM]); cv.drawLine(x + 14, 55, x + 24, 47, pal[R_STEM]);
      drawArt(A_LEAF, x, 90, SK_LEAF); break;
    case OB_HAWK:
    case OB_CROW: drawArt(fmodf(o.phase, 1.f) < 0.5f ? A_BUP : A_BDN, x, y, o.type == OB_HAWK ? SK_HAWK : SK_CROW); break;
    case OB_RIVAL: drawArt(((int)(o.phase * 10)) & 1 ? A_RUN2 : A_RUN1, x, y, SK_RIVAL, true); break;
  }
}
static void drawRunner(uint32_t now) {
  int bottom = GROUND_Y + (int)ny;
  if (ducking) drawArt(((int)(scroll / 12.f)) & 1 ? A_DUCK2 : A_DUCK1, NUT_X, bottom - 18, SK_NUTTY);
  else drawArt((onGround && (((int)(scroll / 16.f)) & 1)) ? A_RUN2 : A_RUN1, NUT_X, bottom - 28, SK_NUTTY);
  if (bonked) {
    float a = now / 180.f;
    for (int i = 0; i < 3; i++) {
      float ang = a + i * 2.094f;
      int sx = NUT_X + 28 + (int)(9 * cosf(ang)), sy = bottom - 32 + (int)(3 * sinf(ang));
      cv.drawFastHLine(sx - 2, sy, 5, pal[R_BEAK]); cv.drawFastVLine(sx, sy - 2, 5, pal[R_BEAK]);
    }
  }
}

// ------------------------------------------------------------ used by the pet game
void dashReset(int furColor) {
  furIdx = (furColor >= 0 && furColor < 3) ? furColor : 0;
  for (int i = 0; i < MAX_OBS; i++) obs[i].on = false;
  scroll = 0; cloudScroll = 0; scoreF = 0; score = 0; lastMilestone = 0;
  speed = START_SPEED; distSinceSpawn = 0; nextGap = 260;
  ny = 0; vy = 0; onGround = true; ducking = false; jumpQueued = false; bonked = false;
  nightT = 0; blinkT = 0;
}
uint32_t dashScore() { return score; }
bool dashBonked() { return bonked; }
uint32_t dashBonkAt() { return bonkAt; }
void dashInput(bool jp, bool jh, bool dp, bool dh) { jumpPress = jp; jumpHeld = jh; duckPress = dp; duckHeld = dh; }
// returns true on the frame the runner bonks
bool dashUpdate(float dt, uint32_t now, bool started) {
  if (bonked) { return false; }
  if (!started) { scroll += 40.f * dt; cloudScroll += 6.f * dt; return false; }
  if (jumpPress) { jumpQueued = true; jumpQueuedAt = now; }
  if (jumpQueued && now - jumpQueuedAt > JUMP_BUFFER_MS) jumpQueued = false;
  if (onGround && jumpQueued) { vy = -JUMP_V; onGround = false; jumpQueued = false; beep(660, 30); }
  if (!onGround) {
    if (vy < -JUMP_CUT && !jumpHeld) vy = -JUMP_CUT;
    float g = GRAVITY;
    if (duckHeld) { g *= FAST_FALL_G; if (duckPress && vy < 120.f) vy = 120.f; }
    vy += g * dt; ny += vy * dt;
    if (ny >= 0) { ny = 0; vy = 0; onGround = true; }
  }
  ducking = onGround && duckHeld;
  speed = START_SPEED + scoreF * SPEED_RAMP; if (speed > MAX_SPEED) speed = MAX_SPEED;
  float d = speed * dt;
  scroll += d; cloudScroll += speed * 0.08f * dt;
  scoreF += d / 8.f; score = (uint32_t)scoreF;
  if (score / 100 > lastMilestone) { lastMilestone = score / 100; blinkT = 0.9f; beep(1320, 45); }
  if (blinkT > 0) blinkT -= dt;
  float nightTarget = ((int)(score % NIGHT_CYCLE) >= NIGHT_START) ? 1.f : 0.f;
  if (nightT < nightTarget) nightT = fminf(nightTarget, nightT + dt * 0.6f);
  if (nightT > nightTarget) nightT = fmaxf(nightTarget, nightT - dt * 0.6f);
  distSinceSpawn += d;
  if (distSinceSpawn >= nextGap) spawnObstacle();
  Box nb = nuttyBox();
  for (int i = 0; i < MAX_OBS; i++) {
    Ob& o = obs[i];
    if (!o.on) continue;
    o.x -= (speed + o.vx) * dt;
    if (o.type == OB_CHIP) o.phase += dt / 1.3f;
    else if (o.type == OB_HAWK) o.phase += dt * 4.f;
    else if (o.type == OB_CROW) o.phase += dt * 3.f;
    else if (o.type == OB_RIVAL) o.phase += dt * 2.2f;
    if (o.x + o.w < -4) { o.on = false; continue; }
    if (overlap(nb, obBox(o))) { bonked = true; bonkAt = now; ducking = false; return true; }
  }
  return false;
}
void dashDraw(uint32_t now, bool started, uint32_t best) {
  buildPalette();
  drawBackground(now);
  for (int i = 0; i < MAX_OBS; i++) if (obs[i].on) drawObstacle(obs[i]);
  drawRunner(now);
  char buf[32];
  bool hide = blinkT > 0 && ((now / 110) & 1);
  if (hide) snprintf(buf, sizeof(buf), "HI %05lu", (unsigned long)best);
  else snprintf(buf, sizeof(buf), "HI %05lu  %05lu", (unsigned long)best, (unsigned long)score);
  if (hide) textAt(buf, W - 3 - 16 * 6, 3, 1, pal[R_TEXT]); else textR(buf, W - 3, 3, 1, pal[R_TEXT]);
  if (!started) {
    cv.fillRoundRect(30, 14, 180, 46, 6, pal[R_PANEL]);
    cv.drawRoundRect(30, 14, 180, 46, 6, pal[R_TEXT]);
    textCX("BLACK RIVER DASH", W / 2, 19, 1, pal[R_TEXT]);
    textCX(DEV("Space: jump   . : duck", "FRONT: jump  SIDE: duck"), W / 2, 33, 1, pal[R_TEXT]);
    textCX(DEV("Space to run!", "Press FRONT to run!"), W / 2, 46, 1, pal[R_TEXT]);
  } else if (bonked) {
    cv.fillRoundRect(60, 26, 120, 26, 6, pal[R_PANEL]);
    cv.drawRoundRect(60, 26, 120, 26, 6, pal[R_TEXT]);
    textCX("BONKED!", W / 2, 31, 2, pal[R_TEXT]);
  }
}

}  // namespace brd

// ================== END Black River Dash ==================
// ============================================================ 10 BEAVER LOG HOP
// Front button hops forward (up the river), side button hops back.
// Kid: no tilt, sticky paws. Adult/Grey: Normal (tilt to walk on the log) or No-Tilt Challenge (1.5x nuts).
#define LH_MAXL 5
int lhLanes = 3, lhLane = -1, lhCross = 0, lhLives = 3, lhPhase = 0, lhChoice = 0;
int lhKind[LH_MAXL];                  // 0 logs, 1 logs with rotten ones, 2 turtles, 3 rapids, 4 beaver towing a branch
float lhSpeed[LH_MAXL], lhOff[LH_MAXL], lhPeriod[LH_MAXL], lhLen[LH_MAXL];
float lhX = 0;
bool lhChallenge = false, lhSticky = true;
uint32_t lhSplashT = 0, lhStandT = 0, lhHopT = 0;
int lhStandLog = -1;
int lhLaneH() { return imin(28, (SCR_H - 12 - 32) / lhLanes); }
int lhBankH() { return (SCR_H - 12 - lhLaneH() * lhLanes) / 2; }   // the banks take the extra room
int lhLaneY(int lane) { return SCR_H - lhBankH() - (lane + 1) * lhLaneH(); }   // top of the lane
void lhSetup() {
  static const int tLN[4][3] = {{2, 2, 3}, {2, 3, 4}, {3, 4, 5}, {4, 5, 5}};
  lhLanes = tLN[ageTier()][difficulty];
  float ws = SCR_W / 135.0f;
  for (int i = 0; i < lhLanes; i++) {
    int k = 0;
    if (ageTier() >= 2) { if (i == 1) k = 1; if (i == 2) k = 2; }
    if (ageTier() == 3) { if (i == 3) k = 4; if (i == lhLanes - 1 && i != 3) k = 3; }
    lhKind[i] = k;
    float base = (14 + i * 5 + gStep() * 3) * ws;
    lhSpeed[i] = base * (k == 3 ? 1.8f : k == 4 ? 1.5f : 1.0f) * ((i % 2) ? -1 : 1);
    lhLen[i] = (k == 2 ? 34 : k == 4 ? 30 : 38 + (int)rnd(14)) * (ageTier() <= 1 ? 1.25f : 1.0f);
    lhPeriod[i] = lhLen[i] + (ageTier() <= 1 ? 30 : 42) * ws * (k == 3 ? 1.3f : 1.0f);
    lhOff[i] = rnd(100);
  }
}
void logHopInit() {
  lhSetup();
  lhLane = -1; lhX = SCR_W / 2; lhCross = 0; lhLives = 3; lhSplashT = 0; lhStandLog = -1;
  lhSticky = ageTier() <= 1;
  lhChallenge = false;
  lhPhase = (ageTier() >= 2 && !IS_CARDPUTER) ? 0 : 1;   // grown-ups on the Stick pick Normal (tilt) or Challenge (buttons); the Cardputer uses arrows
  lhChoice = 0;
}
float lhSpan(int lane) { return ceilf((SCR_W + lhPeriod[lane]) / lhPeriod[lane]) * lhPeriod[lane]; }
float lhLogX(int lane, int j) {               // left edge of log j
  float span = lhSpan(lane);
  float x = fmodf(j * lhPeriod[lane] + lhOff[lane], span);
  if (x < 0) x += span;
  return x - lhPeriod[lane];
}
int lhLogCount(int lane) { return (int)(lhSpan(lane) / lhPeriod[lane]); }
bool lhRotten(int lane, int j) { return lhKind[lane] == 1 && (j % 3) == 1; }
bool lhDived(int lane, int j, uint32_t now) { if (lhKind[lane] != 2) return false; uint32_t c = (now + j * 900) % 4200; return c > 3100; }
int lhLogAt(int lane, float x, uint32_t now) {
  int n = lhLogCount(lane);
  for (int j = 0; j < n; j++) { float lx = lhLogX(lane, j); if (x > lx + 3 && x < lx + lhLen[lane] - 3 && !lhDived(lane, j, now)) return j; }
  return -1;
}
void lhSplash(uint32_t now) {
  lhLives--; lhSplashT = now; PLAY(J_SPLASH); lhStandLog = -1;
}
void lhFinish() {
  int sc = lhCross * 10 + lhLives * 3;
  int n = lhCross * 2; if (lhChallenge) n = (n * 3 + 1) / 2;
  char b[70]; snprintf(b, sizeof(b), "%d crossing%s%s!", lhCross, lhCross == 1 ? "" : "s", lhChallenge ? " (No-Tilt Challenge)" : "");
  gameEnd(lhCross >= 3 ? winTitle() : "Splashy fun!", b, sc, n, 6 + lhCross * 4);
}
void logHopUpdate(uint32_t now) {
  float dt = gDt(now);
  tiltBaselineTick(now);
  if (lhPhase == 0) {
    if (evBc || evBh || evLeft || evRight) { lhChoice = 1 - lhChoice; PLAY(J_CLICK); }
    if (evAc || evAh) { lhChallenge = lhChoice == 1; lhPhase = 1; PLAY(J_PICK); gT0 = now; gTiltN = 0; gTiltSum = 0; }
    return;
  }
  for (int i = 0; i < lhLanes; i++) lhOff[i] += lhSpeed[i] * dt;
  if (lhSplashT) {
    if (since(now, lhSplashT) < 1100) return;
    lhSplashT = 0;
    if (lhLives <= 0) { lhFinish(); return; }
    lhLane = -1; lhX = SCR_W / 2;
  }
  bool fwd = evAp || (IS_CARDPUTER && evUp);
  bool back = IS_CARDPUTER ? evDown : evBp;
  if (fwd || back) {
    int nl = lhLane + (fwd ? 1 : -1);
    if (nl >= -1 && nl <= lhLanes) {
      lhLane = nl; lhHopT = now; beep(fwd ? 900 : 700, 25);
      if (lhLane == lhLanes) {                            // made it across!
        lhCross++; PLAY(J_REWARD);
        if (lhCross >= 5) { lhFinish(); return; }
        lhLane = -1; lhX = SCR_W / 2;
      } else if (lhLane >= 0) {
        int j = lhLogAt(lhLane, lhX, now);
        if (j < 0) { lhSplash(now); return; }
        if (j != lhStandLog) { lhStandLog = j; lhStandT = now; }
      } else lhStandLog = -1;
    }
  }
  if (lhLane >= 0 && lhLane < lhLanes) {
    lhX += lhSpeed[lhLane] * dt;                         // the log carries you
    bool walk = ageTier() >= 2 && !lhChallenge;
    if (walk) {
      bool l, r; steerKeys(&l, &r);
      if (IS_CARDPUTER && (l || r)) lhX += (r ? 1 : -1) * 50 * dt;
      else if (tiltCal && !IS_CARDPUTER) lhX += tiltValue() * 55 * dt;
    }
    if (lhSticky) lhX = clampf(lhX, 8, SCR_W - 8);
    else if (lhX < 2 || lhX > SCR_W - 2) { lhSplash(now); return; }
    if (!lhSticky) {
      int j = lhLogAt(lhLane, lhX, now);
      if (j < 0) { lhSplash(now); return; }
      if (j != lhStandLog) { lhStandLog = j; lhStandT = now; }
      if (lhRotten(lhLane, j) && since(now, lhStandT) > 1400) { lhSplash(now); toast("The rotten log sank!"); return; }
    } else if (lhKind[lhLane] == 2) {
      int n = lhLogCount(lhLane); bool safe = false;
      for (int j = 0; j < n; j++) { float lx = lhLogX(lhLane, j); if (lhX > lx - 4 && lhX < lx + lhLen[lhLane] + 4 && !lhDived(lhLane, j, now)) safe = true; }
      if (!safe) { lhSplash(now); return; }
    }
  } else lhX = clampf(lhX, 8, SCR_W - 8);
}
void logHopDraw(uint32_t now) {
  useSnapshot();
  bool w = isWideScreen();
  if (lhPhase == 0) {
    drawSignBg();
    drawTitleBar("LOG HOP", C_SIGNBAR, -1);
    drawWrap("How do you want to hop?", SCR_W / 2, 30, 1, C_CREAM, SCR_W - 16);
    for (int i = 0; i < 2; i++) {
      int bw = w ? 104 : SCR_W - 24, bx = w ? 12 + i * (bw + 8) : 12, by = w ? 50 : 50 + i * 44;
      bool s = lhChoice == i;
      cv.fillRoundRect(bx, by, bw, 36, 6, s ? C_MENUHI : C_MENU);
      if (s) cv.drawRoundRect(bx, by, bw, 36, 6, TFT_YELLOW);
      textCX(i ? "Challenge" : "Normal", bx + bw / 2, by + 6, 1, C_CREAM);
      textCX(i ? "no tilt, 1.5x nuts" : (IS_CARDPUTER ? ", / to walk" : "tilt to walk"), bx + bw / 2, by + 20, 1, C_DIM);
    }
    gameHelp(DEV("\x1B\x1A switch  Enter: go", "SIDE switch FRONT go"));
    return;
  }
  cv.fillScreen(T(C_RIVER));
  int bh = lhBankH(), lh_ = lhLaneH();
  cv.fillRect(0, SCR_H - bh, SCR_W, bh, snapSnow ? C_SNOW : T(C_GRASS));
  cv.fillRect(0, 12, SCR_W, bh, snapSnow ? C_SNOW : T(C_GRASS));
  for (int x = 6; x < SCR_W; x += 22) { drawSmallAcorn(x, 12 + bh / 2 + 2, C_NUT); }
  for (int i = 0; i < lhLanes; i++) {
    int y = lhLaneY(i);
    if (lhKind[i] == 3) for (int k = 0; k < 5; k++) cv.drawFastHLine((k * 47 + (int)lhOff[i] * 2) % SCR_W, y + 3 + k * (lh_ - 6) / 5, 10, TFT_WHITE);
    else cv.drawFastHLine(((int)lhOff[i] * 3) % SCR_W, y + lh_ / 2, 6, T(C_RIVERL));
    int n = lhLogCount(i);
    for (int j = 0; j < n; j++) {
      int lx = (int)lhLogX(i, j), lw = (int)lhLen[i];
      if (lx > SCR_W || lx + lw < 0) continue;
      if (lhKind[i] == 2) {                                // turtles
        bool dv = lhDived(i, j, now);
        for (int k = 0; k < 3; k++) {
          int tx = lx + 6 + k * 11;
          if (dv) cv.drawEllipse(tx, y + lh_ / 2, 5, 2, T(C_RIVERL));
          else { cv.fillEllipse(tx, y + lh_ / 2, 5, 4, rgb(60, 90, 50)); cv.fillCircle(tx + 5 * (lhSpeed[i] > 0 ? 1 : -1), y + lh_ / 2, 2, rgb(90, 120, 70)); }
        }
      } else if (lhKind[i] == 4) {                         // beaver towing a branch
        cv.fillRoundRect(lx, y + 3, lw - 10, lh_ - 6, 3, C_TRUNKD);
        int bx = lhSpeed[i] > 0 ? lx + lw - 6 : lx - 4;
        cv.fillEllipse(bx, y + lh_ / 2, 7, 5, rgb(110, 70, 40)); cv.fillCircle(bx + (lhSpeed[i] > 0 ? 5 : -5), y + lh_ / 2 - 2, 3, rgb(110, 70, 40));
      } else {
        bool rot_ = lhRotten(i, j);
        uint16_t c = rot_ ? rgb(95, 80, 60) : C_TRUNK;
        cv.fillRoundRect(lx, y + 2, lw, lh_ - 4, 4, c);
        cv.drawFastHLine(lx + 4, y + lh_ / 2, lw - 8, rot_ ? rgb(70, 60, 45) : C_TRUNKD);
        cv.fillEllipse(lx + lw - 3, y + lh_ / 2, 3, lh_ / 2 - 3, C_NUTL);
        if (rot_) { cv.fillCircle(lx + lw / 2, y + 5, 2, TFT_BLACK); cv.drawLine(lx + lw / 2 - 3, y + 4, lx + lw / 2 + 3, y + 6, TFT_BLACK); }   // a beetle
        if (rot_ && lhLane == i && lhStandLog == j && !lhSticky && since(now, lhStandT) > 700) cv.drawRoundRect(lx, y + 2, lw, lh_ - 4, 4, C_RED);
      }
    }
  }
  int py = lhLane < 0 ? SCR_H - 2 : lhLane >= lhLanes ? 12 + bh : lhLaneY(lhLane) + lh_ - 3;
  int hop = since(now, lhHopT) < 180 ? (int)(sinf(since(now, lhHopT) / 180.0f * 3.14f) * 6) : 0;
  setFur(fur);
  if (lhSplashT) { cv.drawEllipse((int)lhX, py - 4, 6 + (int)(since(now, lhSplashT) / 100), 3, TFT_WHITE); textC("Splash!", SCR_H / 2 - 4, 2, TFT_WHITE); }
  else drawSquirrel(1, (int)lhX, py, now, 3, 0, hop, 0);
  cv.fillRect(0, 0, SCR_W, 12, C_MENU);
  char b[40]; snprintf(b, sizeof(b), "Across %d/5%s", lhCross, lhChallenge ? "  1.5x" : "");
  textAt(b, 3, 2, 1, C_CREAM);
  drawLives(lhLives, 3);
}

// ============================================================ 19 SNOWSHOE HARE SKI SLALOM
// Down the Thompson Park sledding hill. Steer between the flags, miss the trees.
#define SK_OBJ 8
float skiX = 0, skiV = 0, skiDist = 0, skiSpeed = 60;
int skiGates = 0, skiPassed = 0, skiMissed = 0, skiLives = 3, skiNext = 0;
float soY[SK_OBJ], soX[SK_OBJ]; int8_t soK[SK_OBJ]; int8_t soDone[SK_OBJ];   // kind 0 gate 1 tree
uint32_t skiCrashT = 0;
int skiGap = 40;
int skiPlayerY() { return isWideScreen() ? 46 : 70; }
void skiSpawn(float y) {
  for (int i = 0; i < SK_OBJ; i++) if (soK[i] < 0) {
    bool tree = skiNext % 3 == 2 && gStep() >= 1;
    soK[i] = tree ? 1 : 0; soDone[i] = 0; soY[i] = y;
    if (tree) soX[i] = 20 + rnd(SCR_W - 40);
    else { int m = skiGap / 2 + 10; soX[i] = m + rnd(imax(1, SCR_W - 2 * m)); }   // both flags always on screen (12/14)
    if (!tree) skiGates++;
    skiNext++;
    return;
  }
}
void skiInit() {
  static const int tG[5] = {60, 52, 44, 36, 30};
  static const int tS[5] = {50, 62, 75, 88, 98};
  skiGap = tG[gStep()]; skiSpeed = tS[gStep()];
  if (isWideScreen()) skiGap = skiGap * 5 / 4;
  for (int i = 0; i < SK_OBJ; i++) soK[i] = -1;
  skiX = SCR_W / 2; skiV = 0; skiDist = 0; skiGates = 0; skiPassed = 0; skiMissed = 0; skiLives = 3; skiNext = 0; skiCrashT = 0;
  for (int k = 0; k < 4; k++) skiSpawn(SCR_H + 20 + k * 55);
}
void skiFinish() {
  int sc = imax(0, skiPassed * 2 - skiMissed);
  char b[70]; snprintf(b, sizeof(b), "Through %d gates, missed %d.", skiPassed, skiMissed);
  gameEnd(skiPassed >= 15 ? winTitle() : "Wheee! Good run!", b, sc, sc / 6, 6 + imin(skiPassed, 14));
}
void skiUpdate(uint32_t now) {
  float dt = gDt(now);
  tiltBaselineTick(now);
  if (since(now, gT0) < 1600) return;
  bool l, r; steerKeys(&l, &r);
  float steer = (l || r) ? (r ? 1.0f : -1.0f) * (l && r ? 0 : 1) : (tiltCal ? tiltValue() : 0);
  skiV += (steer * 160 - skiV) * clampf(dt * 5, 0, 1);
  skiX = clampf(skiX + skiV * dt * SCR_W / 135.0f, 8, SCR_W - 8);
  bool crashed = skiCrashT && since(now, skiCrashT) < 900;
  float sp = crashed ? 0 : skiSpeed + skiDist * 0.01f;
  skiDist += sp * dt;
  int py = skiPlayerY();
  float far = -100;
  for (int i = 0; i < SK_OBJ; i++) if (soK[i] >= 0) {
    soY[i] -= sp * dt;
    if (soY[i] > far) far = soY[i];
    if (!soDone[i] && soY[i] < py) {
      soDone[i] = 1;
      if (soK[i] == 0) { if (fabsf(skiX - soX[i]) < skiGap / 2 + 4) {     // touching a flag counts as through (12/14)
         skiPassed++; beep(1400, 30); } else { skiMissed++; PLAY(J_NO); } }
    }
    if (soK[i] == 1 && !crashed && fabsf(soY[i] - py) < 6 && fabsf(skiX - soX[i]) < 8) { skiLives--; skiCrashT = now; PLAY(J_SPLASH); if (skiLives <= 0) { skiFinish(); return; } }
    if (soY[i] < -30) soK[i] = -1;
  }
  if (skiNext < 30 && far < SCR_H + 10) skiSpawn(imax((int)far + 50, SCR_H + 10));
  if (skiNext >= 30 && far < -25) skiFinish();
}
void skiDraw(uint32_t now) {
  useSnapshot();
  cv.fillScreen(C_SNOW);
  for (int i = 0; i < 12; i++) { int y = (int)(i * 23 - skiDist) % (SCR_H + 20); if (y < 0) y += SCR_H + 20; cv.drawFastHLine((i * 37) % SCR_W, y, 6, C_SNOWS); }
  for (int i = 0; i < SK_OBJ; i++) if (soK[i] >= 0) {
    int x = (int)soX[i], y = (int)soY[i];
    if (soK[i] == 1) { cv.fillTriangle(x, y - 16, x - 8, y, x + 8, y, C_TREE); cv.fillTriangle(x, y - 10, x - 6, y + 3, x + 6, y + 3, C_TREE2); cv.fillRect(x - 1, y + 3, 3, 3, C_TRUNK); cv.fillTriangle(x, y - 16, x - 3, y - 11, x + 3, y - 11, TFT_WHITE); }
    else {
      uint16_t c = (i % 2) ? C_RED : rgb(40, 80, 200);
      for (int s = -1; s <= 1; s += 2) { int fx = x + s * skiGap / 2; cv.drawFastVLine(fx, y - 12, 13, C_DARK); cv.fillTriangle(fx, y - 12, fx + 7 * s, y - 9, fx, y - 6, soDone[i] ? C_DIM : c); }
    }
  }
  int py = skiPlayerY(), x = (int)skiX;
  bool crashed = skiCrashT && since(now, skiCrashT) < 900;
  setFur(fur);
  cv.drawLine(x - 9, py + 1, x + 9, py + 1 + (int)(skiV / 60), C_RED);     // skis
  cv.drawLine(x - 9, py + 3, x + 9, py + 3 + (int)(skiV / 60), C_RED);
  drawSquirrel(1, x, py, now, crashed ? 1 : 3, crashed ? 2 : 0, 0, 0);
  if (crashed) { drawSkiggles(x, py - 30, now); }
  cv.fillRect(0, 0, SCR_W, 12, C_MENU);
  char b[40]; snprintf(b, sizeof(b), "Gates %d  Missed %d", skiPassed, skiMissed);
  textAt(b, 3, 2, 1, C_CREAM);
  drawLives(skiLives, 3);
  if (since(now, gT0) < 1600) { textC("Thompson Park hill!", SCR_H / 2 + 10, 1, C_DARK); textC(tiltCal ? "Tilt to steer" : DEV("\x1B\x1A to steer", "FRONT left SIDE right"), SCR_H / 2 + 22, 1, C_DARK); }
}

// ============================================================ 20 PHOENIX SLING LOAD
// A Chinook carries an acorn crate on a long rope. Let go at the right moment.
float slHx = 0, slVx = -40, slCx = 0, slCy = 0, slCvx = 0, slCvy = 0, slSwingA = 0.35f, slWind = 0;
int slDrop = 1, slScore = 0, slPhase = 0, slPad = 0, slPadW = 30, slLast = 0;
uint32_t slT = 0;
int slGround() { return SCR_H - 14; }
int slHeliY() { return isWideScreen() ? 24 : 36; }
float slRope() { return isWideScreen() ? 30 : 46; }
void slNewPass(uint32_t now) {
  slVx = -(40 + gStep() * 8) * SCR_W / 135.0f; slHx = SCR_W + 40;
  slPad = 20 + (int)rnd(SCR_W - 60);
  slWind = ageTier() == 3 ? (int)rnd(31) - 15 : 0;
  slPhase = 0; slT = now;
}
void slingInit() {
  static const int tPW[5] = {44, 36, 30, 24, 20};
  slPadW = tPW[gStep()]; slDrop = 1; slScore = 0; slSwingA = 0.25f + gStep() * 0.06f;
  slNewPass(nowMs());
}
float slAngle(uint32_t now) { return slSwingA * sinf(since(now, slT) / 1000.0f * 2.6f); }
void slingUpdate(uint32_t now) {
  float dt = gDt(now);
  if (slPhase == 0) {
    slHx += slVx * dt;
    float a = slAngle(now);
    slCx = slHx + sinf(a) * slRope(); slCy = slHeliY() + cosf(a) * slRope();
    if (evAp) {
      float w = slSwingA * 2.6f * cosf(since(now, slT) / 1000.0f * 2.6f);   // swing speed
      slCvx = slVx + w * slRope() * cosf(a); slCvy = -w * slRope() * sinf(a) * 0.3f;
      slPhase = 1; beep(500, 60);
    }
    if (slHx < -50) { slLast = -1; slPhase = 2; slT = now; PLAY(J_NO); }
  } else if (slPhase == 1) {
    slHx += slVx * dt;
    slCvy += 180 * dt; slCvx += slWind * dt;
    slCx += slCvx * dt; slCy += slCvy * dt;
    if (slCy >= slGround() - 5) {
      slCy = slGround() - 5;
      float d = fabsf(slCx - slPad);
      slLast = d < 5 ? 3 : d < slPadW / 2 ? 2 : d < slPadW / 2 + 14 ? 1 : 0;
      slScore += slLast;
      if (slLast == 3) PLAY(J_WIN); else if (slLast > 0) PLAY(J_REWARD); else PLAY(J_NO);
      slPhase = 2; slT = now;
    }
  } else {
    slHx += slVx * dt;
    if (since(now, slT) > 1400) {
      if (slDrop >= 5) { char b[60]; snprintf(b, sizeof(b), "Delivered %d points of acorns!", slScore);
        gameEnd(slScore >= 10 ? winTitle() : "Good flying!", b, slScore, slScore / 3, 6 + slScore); return; }
      slDrop++; slNewPass(now);
    }
  }
}
void drawCrate(int x, int y) { cv.fillRect(x - 6, y - 5, 12, 10, C_TRUNK); cv.drawRect(x - 6, y - 5, 12, 10, C_TRUNKD); cv.drawLine(x - 6, y - 5, x + 6, y + 5, C_TRUNKD); drawSmallAcorn(x, y - 8, C_NUT); }
void slingDraw(uint32_t now) {
  useSnapshot();
  int gy = slGround();
  setScene(0, gy, SCR_H);
  drawPlace(7, 0, now);
  // the landing pad: a big X by the den tree
  cv.fillRect(slPad - slPadW / 2, gy - 2, slPadW, 4, C_GOLD);
  cv.drawLine(slPad - 4, gy - 2, slPad + 4, gy + 2, C_DARK); cv.drawLine(slPad + 4, gy - 2, slPad - 4, gy + 2, C_DARK);
  drawChinook((int)slHx, slHeliY(), -1, now, false);
  if (slPhase == 0) { cv.drawLine((int)slHx, slHeliY() + 6, (int)slCx, (int)slCy, C_DARK); drawCrate((int)slCx, (int)slCy); }
  else drawCrate((int)slCx, (int)slCy);
  cv.fillRect(0, 0, SCR_W, 12, C_MENU);
  char b[40]; snprintf(b, sizeof(b), "Drop %d/5  Score %d", slDrop, slScore);
  textAt(b, 3, 2, 1, C_CREAM);
  if (slWind) { snprintf(b, sizeof(b), "Wind %s", slWind > 0 ? ">>" : "<<"); textR(b, SCR_W - 4, 2, 1, C_ORANGE); }
  if (slPhase == 2) { const char* m = slLast == 3 ? "Bullseye!" : slLast == 2 ? "On the pad!" : slLast == 1 ? "Close!" : slLast < 0 ? "Too late!" : "Missed!"; textC(m, SCR_H / 2, 2, slLast >= 2 ? C_GOLD : C_DARK); }
  else if (slPhase == 0) gameHelp(DEV("Enter: release!", "FRONT: release!"));
}

// ============================================================ 21 APACHE PATROL
// Rebuilt Flappy-style (12/6, his pick): tap to lift, glide down. Fly INTO the good stuff
// (fuel, training balloons, deer to spot, a kayaker to rescue), dodge storms and eagles.
// A briefing card first shows what everything is. Never a crash: too low = "Pull up!" bounce.
#define AP_OBJ 6
#define AP_POP 4
float apY = 50, apVy = 0, apFuel = 100, apDist = 0;
int apScore = 0, apSpot = 0, apRescue = 0, apPop = 0, apPhase = 0;
float aoX[AP_OBJ], aoY[AP_OBJ]; int8_t aoK[AP_OBJ]; int8_t aoM[AP_OBJ];   // aoM: a balloon already counted as missed   // 0 deer 1 eagle 2 balloon 3 kayaker 4 fuel 5 storm
uint32_t apHawkT = 0, apBumpT = 0, apNextSpawn = 0, apFly0 = 0, apLowT = 0;
int apHawkX = 0;
float popX[AP_POP], popY[AP_POP]; uint32_t popT[AP_POP]; char popS[AP_POP][16]; uint16_t popC[AP_POP];
const uint32_t AP_LEN = 60000;
int apGround() { return SCR_H - 12; }
int apX() { return isWideScreen() ? 46 : 32; }
void apPopup(float x, float y, const char* t, uint16_t col) {      // a word floats up where it happened
  int k = 0; for (int i = 1; i < AP_POP; i++) if (popT[i] < popT[k]) k = i;
  popX[k] = x; popY[k] = y; popT[k] = nowMs(); popC[k] = col;
  strncpy(popS[k], t, sizeof(popS[k]) - 1); popS[k][sizeof(popS[k]) - 1] = 0;
}
void apSpawn(uint32_t now) {
  for (int i = 0; i < AP_OBJ; i++) if (aoK[i] < 0) {
    int r = (int)rnd(100);
    int k = r < 16 ? 0 : r < 28 ? 1 : r < 52 ? 2 : r < 62 ? 3 : r < 80 ? 4 : 5;
    if (gStep() <= 1 && (k == 5 || k == 1) && rnd(2)) k = 2;      // little pilots get more balloons, fewer storms
    aoK[i] = k; aoX[i] = SCR_W + 20; aoM[i] = 0;
    int top = 24, gnd = apGround();
    aoY[i] = (k == 0) ? gnd - 2 : (k == 3) ? gnd - 9 : top + rnd(imax(10, gnd - top - 34));
    if ((k == 5 || k == 1) && rnd(100) < 40) aoY[i] = 18 + rnd(6);   // the top isn't a safe hiding spot (12/14: hugging the top forever)
    return;
  }
}
void apacheInit() {
  for (int i = 0; i < AP_OBJ; i++) aoK[i] = -1;
  for (int i = 0; i < AP_POP; i++) popT[i] = 0;
  apY = SCR_H / 2; apVy = 0; apFuel = 100; apDist = 0; apScore = 0; apSpot = 0; apRescue = 0; apPop = 0;
  apHawkT = 0; apBumpT = 0; apLowT = 0; apPhase = 0; apFly0 = 0;
}
void apFinish(bool made) {
  if (made) apScore += 10;
  char b[100];
  snprintf(b, sizeof(b), "%s Spotted %d, popped %d balloons, %d rescue%s.", made ? "Pilot Squirrel Hunter XP landed at Fort Drum!" : "Out of fuel. Squirrel Hunter XP landed safe.",
           apSpot, apPop, apRescue, apRescue == 1 ? "" : "s");
  gameEnd(made ? "Mission done!" : "Good flying!", b, apScore, apScore / 6, 8 + imin(apScore / 2, 14));
}
bool apFlap() { return evAp || (IS_CARDPUTER && (evUp || evKey == 'w')); }
void apacheUpdate(uint32_t now) {
  float dt = gDt(now);
  if (apPhase == 0) {                                     // the briefing card waits for the pilot
    if (since(now, gT0) > 600 && apFlap()) { apPhase = 1; apFly0 = now; apNextSpawn = now + 1200; apVy = 0; PLAY(J_CLICK); }
    return;
  }
  uint32_t el = since(now, apFly0);
  int top = 16, gnd = apGround() - 12;
  float lift = SCR_H * 0.62f, grav = SCR_H * 1.05f;
  if (apFlap()) { apVy = -lift; beep(500, 15); }          // tap to lift
  apVy = clampf(apVy + grav * dt, -lift, lift * 0.8f);    // then it glides down
  apY += apVy * dt;
  if (apY < top) { apY = top; apVy = 0; }
  if (apY >= gnd) {                                       // too low: bounce up, never a crash
    apY = gnd; apVy = -lift * 0.8f;
    if (since(now, apLowT) > 700) { apLowT = now; apFuel -= 4; PLAY(J_NO); apPopup(apX(), gnd - 16, "Pull up! -4", C_RED); }
  }
  float sp = (55 + gStep() * 6) * SCR_W / 135.0f;
  apDist += sp * dt;
  apFuel -= (1.5f + gStep() * 0.15f) * dt;                // a full tank almost makes the trip; storms and bumps are what cost you
  if ((int32_t)(now - apNextSpawn) >= 0) { apSpawn(now); apNextSpawn = now + 900 + rnd(1100 - gStep() * 120); }
  int ax = apX();
  for (int i = 0; i < AP_OBJ; i++) if (aoK[i] >= 0) {
    int k = aoK[i];
    aoX[i] -= sp * dt * (k == 1 ? 1.3f : 1.0f);
    if (k == 1) aoY[i] += sinf(now * 0.004f + i) * 0.4f;
    float dy = fabsf(aoY[i] - apY);
    bool touch = fabsf(aoX[i] - ax) < 18 && dy < (k == 0 || k == 3 ? 22 : 13);   // ground things: fly low over them
    if (touch) {
      if (k == 4) { apFuel = imin(100, (int)apFuel + 30); PLAY(J_PICK); apPopup(aoX[i], aoY[i], "+Fuel", TFT_GREEN); aoK[i] = -1; continue; }
      if (k == 2) { apPop++; apScore += 2; PLAY(J_PICK); apPopup(aoX[i], aoY[i], "Pop! +2", C_GOLD); aoK[i] = -1; continue; }
      if (k == 0) { apSpot++; apScore += 2; PLAY(J_REWARD); apPopup(aoX[i], aoY[i] - 18, "Deer! +2", C_GOLD); aoK[i] = -1; continue; }
      if (k == 3) { apRescue++; apScore += 5; apHawkT = now; apHawkX = (int)aoX[i]; PLAY(J_WIN); jAdd(J_BLACKHAWK);
                    apPopup(aoX[i], aoY[i] - 18, "Rescue! +5", C_GOLD); aoK[i] = -1; continue; }
      if ((k == 5 || k == 1) && since(now, apBumpT) > 800) {
        int hit = k == 5 ? 10 : 6;
        apFuel -= hit; apBumpT = now; PLAY(J_WHUP);
        apPopup(aoX[i], aoY[i], k == 5 ? "Storm! -10" : "Bird! -6", C_RED);
        if (k == 1) { aoK[i] = -1; continue; }                // the eagle flies off
      }
    }
    if (k == 2 && !aoM[i] && aoX[i] < ax - 20) {           // a balloon got away: costs fuel (his idea, 12/14)
      aoM[i] = 1; apFuel -= 5; PLAY(J_NO); apPopup(ax + 10, aoY[i], "Missed! -5", C_RED);
    }
    if (aoX[i] < -30) aoK[i] = -1;
  }
  if (apFuel <= 0) { apFinish(false); return; }
  if (el > AP_LEN) { apFinish(true); return; }
}
void drawBalloon(int x, int y) { cv.drawLine(x, y + 7, x, y + 14, C_DARK); cv.fillEllipse(x, y, 6, 7, C_RED); cv.fillCircle(x - 2, y - 3, 1, TFT_WHITE); }
void drawFuelCan(int x, int y) { cv.drawLine(x - 5, y - 10, x, y - 4, C_DIM); cv.drawLine(x + 5, y - 10, x, y - 4, C_DIM); cv.fillEllipse(x, y - 12, 7, 3, TFT_WHITE);
                                 cv.fillRoundRect(x - 4, y - 4, 8, 10, 2, rgb(200, 40, 40)); cv.fillRect(x - 1, y - 6, 3, 2, C_DIM); }
void drawStorm(int x, int y, uint32_t t) { cv.fillCircle(x - 8, y, 9, rgb(70, 70, 85)); cv.fillCircle(x + 6, y - 3, 11, rgb(60, 60, 75)); cv.fillCircle(x + 14, y + 2, 8, rgb(70, 70, 85));
                                           if ((t / 300) % 4 == 0) cv.drawLine(x, y + 8, x - 4, y + 18, TFT_YELLOW); }
void drawKayak(int x, int y, uint32_t t) { cv.fillEllipse(x, y, 12, 3, C_ORANGE); cv.fillCircle(x, y - 5, 3, rgb(240, 200, 160)); cv.fillRect(x - 2, y - 3, 5, 3, C_RED);
                                           int w = (t / 200) % 2 ? 8 : -8; cv.drawLine(x - w, y - 6, x + w, y, C_DARK); }
void apBriefRow(int x, int y, int k, const char* t, uint32_t now) {   // one small picture (fits a 12 px row) + what to do with it
  int cy = y + 2;
  switch (k) {
    case 0: cv.fillRoundRect(x - 6, cy - 2, 11, 5, 2, rgb(150, 100, 60)); cv.fillRect(x + 3, cy - 6, 3, 5, rgb(150, 100, 60));   // deer
            cv.drawFastVLine(x - 5, cy + 3, 3, rgb(110, 70, 40)); cv.drawFastVLine(x + 3, cy + 3, 3, rgb(110, 70, 40));
            cv.drawPixel(x + 3, cy - 7, rgb(110, 70, 40)); cv.drawPixel(x + 6, cy - 7, rgb(110, 70, 40)); break;
    case 1: cv.drawLine(x - 7, cy - 2, x, cy + 1, rgb(90, 60, 40)); cv.drawLine(x, cy + 1, x + 7, cy - 2, rgb(90, 60, 40));   // eagle
            cv.fillCircle(x, cy + 1, 2, rgb(90, 60, 40)); cv.drawPixel(x, cy - 1, TFT_WHITE); break;
    case 2: cv.fillEllipse(x, cy - 2, 4, 5, C_RED); cv.drawLine(x, cy + 3, x, cy + 6, C_DARK); break;                   // balloon
    case 3: cv.fillEllipse(x, cy + 3, 8, 2, C_ORANGE); cv.fillCircle(x, cy - 1, 2, rgb(240, 200, 160)); break;          // kayaker
    case 4: cv.fillRoundRect(x - 3, cy - 2, 7, 8, 2, rgb(200, 40, 40)); cv.fillEllipse(x, cy - 5, 5, 2, TFT_WHITE); break;   // fuel
    default: cv.fillCircle(x - 3, cy, 4, rgb(70, 70, 85)); cv.fillCircle(x + 3, cy - 1, 5, rgb(60, 60, 75));            // storm
             cv.drawLine(x, cy + 4, x - 2, cy + 8, TFT_YELLOW); break;
  }
  textAt(t, x + 12, y - 2, 1, C_CREAM);
}
void apBriefing(uint32_t now) {
  bool w = isWideScreen();
  cv.fillScreen(C_MENU);
  cv.fillRect(0, 0, SCR_W, 12, rgb(20, 30, 25));
  textC("MISSION BRIEFING", 2, 1, C_ORANGE);
  if (w) {
    shxpHead(16, 17, 0, 0);
    textAt("Pilot: Squirrel Hunter XP", 30, 18, 1, C_CREAM);
    textAt("Fly to Fort Drum!", 30, 28, 1, C_DIM);
    static const char* const tL[6] = {"fly in: +fuel", "pop! miss -5", "fly low: spot", "fly low: rescue", "dodge!", "dodge!"};
    static const int tK[6] = {4, 2, 0, 3, 5, 1};
    for (int i = 0; i < 6; i++) apBriefRow(14 + (i % 2) * 118, 52 + (i / 2) * 20, tK[i], tL[i], now);
  } else {
    drawShxpVR(SCR_W / 2, 62, now);                       // the pilot, at home in VR
    textC("Pilot: Squirrel", 66, 1, C_CREAM); textC("Hunter XP", 76, 1, C_CREAM);
    textC("Fly to Fort Drum!", 88, 1, C_DIM);
    static const char* const tL[6] = {"fly in: +fuel", "pop! miss -5", "fly low: spot", "fly low: rescue", "storm: dodge!", "eagle: dodge!"};
    static const int tK[6] = {4, 2, 0, 3, 5, 1};
    for (int i = 0; i < 6; i++) apBriefRow(14, 108 + i * 19, tK[i], tL[i], now);
  }
  if ((now / 600) % 2) textC(DEV("Enter: tap to fly up", "Tap FRONT to fly up"), SCR_H - 12, 1, TFT_YELLOW);
  else textC(DEV("Enter to take off!", "FRONT to take off!"), SCR_H - 12, 1, TFT_YELLOW);
}
void apacheDraw(uint32_t now) {
  if (apPhase == 0) { apBriefing(now); return; }
  useSnapshot();
  int gnd = apGround();
  cv.fillScreen(skyColor());
  for (int i = 0; i < 4; i++) { int span = SCR_W + 80; int cx = ((i * 80 - (int)(apDist * 0.2f)) % span + span) % span - 40; drawCloud(cx, 18 + i * 9, TFT_WHITE); }
  // far bank pines, then the river and the near bank
  for (int i = 0; i < SCR_W / 12 + 2; i++) { int x = i * 12 - ((int)(apDist * 0.5f) % 12); cv.fillTriangle(x, gnd - 30 - (i * 7) % 10, x - 6, gnd - 14, x + 6, gnd - 14, T(C_TREE)); }
  cv.fillRect(0, gnd - 14, SCR_W, 10, T(C_RIVER));
  cv.fillRect(0, gnd - 4, SCR_W, SCR_H - gnd + 4, snapSnow ? C_SNOW : T(C_GRASS));
  uint32_t el = since(now, apFly0);
  if (el > AP_LEN - 1800) { int hx = SCR_W - (int)((el - (AP_LEN - 1800)) / 25); drawHangar(hx, gnd - 2); drawWindsock(hx - 30, gnd - 2, now); }
  for (int i = 0; i < AP_OBJ; i++) if (aoK[i] >= 0) {
    int x = (int)aoX[i], y = (int)aoY[i];
    switch (aoK[i]) {
      case 0: drawDeer(x, y); break;
      case 1: drawEagle(x, y, now); break;
      case 2: drawBalloon(x, y); break;
      case 3: drawKayak(x, gnd - 9, now); break;
      case 4: drawFuelCan(x, y); break;
      default: drawStorm(x, y, now); break;
    }
  }
  if (apHawkT && since(now, apHawkT) < 2400) {
    int hx = apHawkX + 60 - (int)(since(now, apHawkT) / 20);
    drawBlackHawk(hx, gnd - 40, -1, now);
    cv.drawFastVLine(hx, gnd - 34, 22, C_DARK);
  }
  bool bump = apBumpT && since(now, apBumpT) < 400;
  int sT = tint; tint = 0;                                // the player's own Apache is always drawn whole (at night it was just its lights)
  drawApache(apX() + (bump ? (int)rnd(3) - 1 : 0), (int)apY, 1, now);
  tint = sT;
  for (int i = 0; i < AP_POP; i++) if (popT[i] && since(now, popT[i]) < 1100) {      // the floating words
    int up = (int)(since(now, popT[i]) / 40);
    int px = clampi((int)popX[i] - (int)strlen(popS[i]) * 3, 2, SCR_W - (int)strlen(popS[i]) * 6 - 2);
    int py = imax(16, (int)popY[i] - 14 - up);              // never up into the status bar
    textAt(popS[i], px + 1, py + 1, 1, TFT_BLACK);
    textAt(popS[i], px, py, 1, popC[i]);
  }
  cv.fillRect(0, 0, SCR_W, 12, C_MENU);                   // the status bar is drawn last, so nothing covers it
  char b[40]; snprintf(b, sizeof(b), "Score %d", apScore);
  textAt(b, 3, 2, 1, C_CREAM);
  int fw = isWideScreen() ? 60 : 40, fx = SCR_W - fw - 4;
  cv.drawRect(fx, 3, fw, 6, C_CREAM);
  cv.fillRect(fx + 1, 4, (int)((fw - 2) * clampf(apFuel / 100, 0, 1)), 4, apFuel < 25 ? C_RED : TFT_GREEN);
  textR("FUEL", fx - 3, 2, 1, C_DIM);
  int pw = SCR_W - 6; cv.drawFastHLine(3, 13, pw, C_DIM);
  cv.fillCircle(3 + (int)(pw * clampf(el / (float)AP_LEN, 0, 1)), 13, 2, C_GOLD);
  if (el < 1500) textC(DEV("Enter: up", "Tap FRONT: up"), SCR_H / 2, 1, C_DARK);
}

// ============================================================ 18 BLACK RIVER DASH (separate file)
bool dashStarted = false;
void dashInit() { brd::dashReset(fur); dashStarted = false; }
void dashUpdateG(uint32_t now) {
  float dt = gDt(now);
  if (dt > 0.033f) dt = 0.033f;
  bool jp, jh, dp, dh;
  if (IS_CARDPUTER) {
    jp = evAp || evUp || evKey == 'w';
    jh = keyHeld(' ') || keyHeld(';') || keyHeld('w');
    dp = evDown || evKey == 's';
    dh = keyHeld('.') || keyHeld('s');
  } else { jp = evAp; jh = M5.BtnA.isPressed(); dp = evBp; dh = M5.BtnB.isPressed(); }
  if (!dashStarted) { if (jp) { dashStarted = true; PLAY(J_CLICK); jp = false; } }
  brd::dashInput(jp, jh, dp, dh);
  brd::dashUpdate(dt, now, dashStarted);
  if (brd::dashBonked() && since(now, brd::dashBonkAt()) > 1500) {
    uint32_t s = brd::dashScore();
    char b[60]; snprintf(b, sizeof(b), "%s ran %lu on the Black River Trail!", petName(), (unsigned long)s);
    gameEnd(s >= 500 ? winTitle() : "Bonk! Good run!", b, (int)imin((int)s, 60000), (int)(s / 80), 8 + imin((int)s / 60, 14));
  }
}
void dashDrawG(uint32_t now) { brd::dashDraw(now, dashStarted, fam.best[G_DASH][difficulty]); }

// ============================================================ GAME DISPATCH
void gameInit(int g) {
  switch (g) {
    case G_SHELL:  shellInit(false); break;
    case G_MEMORY: memInit(); break;
    case G_HIDE:   hideInit(); break;
    case G_COINS:  coinsInit(); break;
    case G_DICE:   diceInit(); break;
    case G_WHACK:  whackInit(); break;
    case G_HERON:  heronInit(); break;
    case G_RACE:   raceInit(); break;
    case G_MONTE:  shellInit(true); break;
    case G_CATCH:  catchInit(); break;
    case G_LOGHOP: logHopInit(); break;
    case G_SIMON:  simonInit(); break;
    case G_FOX:    foxInit(); break;
    case G_SKIP:   skipInit(); break;
    case G_TTT:    tttInit(); break;
    case G_PEEPER: peeperInit(); break;
    case G_SNOW:   snowInit(); break;
    case G_DROP:   dropInit(); break;
    case G_DASH:   dashInit(); break;
    case G_SKI:    skiInit(); break;
    case G_SLING:  slingInit(); break;
    case G_TRAIL:  trailInit(); break;
    case G_KART:   kartInit(); break;
    default:       apacheInit(); break;
  }
}
// Nuts earned so far (kept when you quit).
int gameProgressNuts() {
  switch (gId) {
    case G_SHELL: case G_MONTE: return shWins;
    case G_MEMORY: return mPairs / 3;
    case G_HIDE:   return hWins;
    case G_COINS:  return coPot;
    case G_DICE:   return dkPot;
    case G_WHACK:  return whScore / 3;
    case G_HERON:  return fiScore / 2;
    case G_CATCH:  return cScore / 4;
    case G_LOGHOP: return lhCross * 2;
    case G_SIMON:  return smBest / 3;
    case G_SKIP:   return skTotal / 6;
    case G_TTT:    return (ttWins * 2 + ttDraws) / 2;
    case G_PEEPER: return pcScore / 8;
    case G_SNOW:   return (sbDodged + sbTag * 3) / 5;
    case G_DROP:   return dScore / 2;
    case G_DASH:   return (int)(brd::dashScore() / 80);
    case G_SKI:    return skiPassed / 3;
    case G_SLING:  return slScore / 3;
    case G_APACHE: return apScore / 6;
    case G_TRAIL:  return trailScore() / 7;
    case G_KART:   return (ktRescue >= 0) ? 0 : kartScore() / 8;   // a runaway loses the run's nuts
    default:       return 0;
  }
}
void gameQuit() {
  int n = gameProgressNuts();
  gameEnd("Game over", n > 0 ? "You kept the nuts you earned." : "Come back and play again soon!", 0, n, 3);
}
void gameUpdateAll(uint32_t now) {
  if (gOver) return;
  if (updatePause()) { gLast = now; return; }
  switch (gId) {
    case G_SHELL: case G_MONTE: shellUpdate(now); break;
    case G_MEMORY: memUpdate(now); break;
    case G_HIDE:   hideUpdate(now); break;
    case G_COINS:  coinsUpdate(now); break;
    case G_DICE:   diceUpdate(now); break;
    case G_WHACK:  whackUpdate(now); break;
    case G_HERON:  heronUpdate(now); break;
    case G_RACE:   raceUpdate(now); break;
    case G_CATCH:  catchUpdate(now); break;
    case G_LOGHOP: logHopUpdate(now); break;
    case G_SIMON:  simonUpdate(now); break;
    case G_FOX:    foxUpdate(now); break;
    case G_SKIP:   skipUpdate(now); break;
    case G_TTT:    tttUpdate(now); break;
    case G_PEEPER: peeperUpdate(now); break;
    case G_SNOW:   snowUpdate(now); break;
    case G_DROP:   dropUpdate(now); break;
    case G_DASH:   dashUpdateG(now); break;
    case G_SKI:    skiUpdate(now); break;
    case G_SLING:  slingUpdate(now); break;
    case G_TRAIL:  trailUpdate(now); break;
    case G_KART:   kartUpdate(now); break;
    default:       apacheUpdate(now); break;
  }
}
void gameDrawAll(uint32_t now) {
  switch (gId) {
    case G_SHELL: case G_MONTE: shellDraw(now); break;
    case G_MEMORY: memDraw(now); break;
    case G_HIDE:   hideDraw(now); break;
    case G_COINS:  coinsDraw(now); break;
    case G_DICE:   diceDraw(now); break;
    case G_WHACK:  whackDraw(now); break;
    case G_HERON:  heronDraw(now); break;
    case G_RACE:   raceDraw(now); break;
    case G_CATCH:  catchDraw(now); break;
    case G_LOGHOP: logHopDraw(now); break;
    case G_SIMON:  simonDraw(now); break;
    case G_FOX:    foxDraw(now); break;
    case G_SKIP:   skipDraw(now); break;
    case G_TTT:    tttDraw(now); break;
    case G_PEEPER: peeperDraw(now); break;
    case G_SNOW:   snowDraw(now); break;
    case G_DROP:   dropDraw(now); break;
    case G_DASH:   dashDrawG(now); break;
    case G_SKI:    skiDraw(now); break;
    case G_SLING:  slingDraw(now); break;
    case G_TRAIL:  trailDraw(now); break;
    case G_KART:   kartDraw(now); break;
    default:       apacheDraw(now); break;
  }
  if (gPaused) drawPause();
}

// ============================================================ RENDER
void render(uint32_t now) {
  if (!lockedMode(mode)) useLiveScene();
  switch (mode) {
    case M_SPLASH:  drawSplash(now); break;
    case M_HATCH:   drawHatch(now); break;
    case M_CARD:    drawCard(now); break;
    case M_ACT:     drawAct(now); break;
    case M_MENU:    drawMenu(now); break;
    case M_STATUS:  drawStatus(now); break;
    case M_ABOUT:   drawAbout(now); break;
    case M_CONFIRM: drawConfirm(now); break;
    case M_WARD:    drawWard(now); break;
    case M_CALIB:   drawCalib(now); break;
    case M_GAME:    gameDrawAll(now); break;
    case M_DEAD:    drawDead(now); break;
    case M_TURN:    drawTurn(now); break;
    case M_JOURNAL: drawJournal(now); break;
    case M_SECRET:  drawSecret(now); break;
    case M_ROLL:    drawRoll(now); break;
    case M_WIPE:    drawWipe(now); break;
    case M_LINK:    drawLink(now); break;
    default:        drawMain(now); break;          // M_MAIN and M_SHAKEEV
  }
  cv.pushSprite(0, 0);
}

// ============================================================ DEEP SLEEP (Power menu)
// The squirrel naps while the device sleeps. On wake, time away is caught up at the nap rate.
void goDeepSleep() {
  bleStop();                                             // MEET-UP off before sleeping
  int b = M5.Power.getBatteryLevel();
  stopMusic();
  saveGame();
  rtcMagic = 0x5147534C; rtcEpoch = epochNow();
  cv.fillScreen(TFT_BLACK);
  textC(stage >= 1 && !dead ? "Shhh... napping." : "Sleeping...", SCR_H / 2 - 14, 1, C_CREAM);
  textC(DEV("Top button wakes it", "FRONT button wakes it"), SCR_H / 2, 1, C_DIM);
  if (b >= 0 && b <= LOWBATT_WARN && !pluggedIn) textC("Plug me in!", SCR_H / 2 + 14, 1, C_RED);
  cv.pushSprite(0, 0);
  delay(1400);
  M5.Display.setBrightness(0);
#ifndef SG_TEST
  esp_sleep_enable_ext0_wakeup((gpio_num_t)(IS_CARDPUTER ? CP_WAKE_GPIO : STICK_WAKE_GPIO), 0);
#endif
  M5.Power.deepSleep(0, true);
}

// ============================================================ MAIN SCREEN INPUT
void updateMain(uint32_t now, float dt) {
  if (evChord || evTop) { openMenu(0); return; }
  if (stage == 0) {
    if (evAc || evAh || evBc || evBh) tapAcorn();
    else if (shaken) doShake(now);
    return;
  }
  if (pendingGrow) { pendingGrow = false; showGrowCards(); return; }
  if (sickNow && !sickCardShown) {
    sickCardShown = true;
    char body[120];
    snprintf(body, sizeof(body), "%s is sick. Fill every circle to help %s feel better.", petName(), himHer());
    queueCard(W_OOPS(), body, "", 3, 9);
    return;
  }
  if (!sickNow) sickCardShown = false;
  if (energy <= 0) { toast("$ fell asleep!"); doRest(true); return; }
  if      (evAh) doExplore();
  else if (evBh) doRest(false);
  else if (evAc) doFeed();
  else if (evBc) doClean();
  else if (shaken) doShake(now);
  if (mode != M_MAIN) return;
  if (isHyper()) { hyperTroubleT += dt; if (hyperTroubleT >= 60) { hyperTroubleT = 0; hyperTrouble(); } }
  placeTimer += dt;                                      // wander somewhere new now and then
  lampTick();
  if (placeTimer > 600 && !inDen()) {
    placeTimer = 0;
    int np = pickPlace(place);
    place = np; fam.place = place; sceneSeed = esp_random(); fam.sceneSeed = sceneSeed;
  }
  updateBehavior(now, dt);
  barsHidden = since(now, lastInput) > BARS_HIDE_MS;
}

// ============================================================ SETUP
void setup() {
#ifndef SG_TEST
  Serial.begin(115200);                                  // the battery log prints here when the PC types "log"
#endif
  auto cfg = M5.config();
  cfg.internal_imu = true;
  cfg.internal_spk = true;
  M5.begin(cfg);
  IS_CARDPUTER = detectCardputer();
#if HAS_CP_LIB
  if (IS_CARDPUTER) { M5Cardputer.begin(cfg, true); IS_CARDPUTER = true; }
#endif
  // StickS3: the 5V boost (power for the add-on port) stays OFF. The game uses no add-ons, and the
  // Field Test (12/13) showed boost ON = dead in ~1 h 37 m, OFF = 3 h 55 m.
  if (!IS_CARDPUTER) M5.Power.setExtOutput(false);
  M5.update();
  if (IS_CARDPUTER) findCardputerRotation();
  cv.setColorDepth(16);
  loadSettings();
  applyVolume();

  bool wipeAsk = !IS_CARDPUTER && M5.BtnA.isPressed() && M5.BtnB.isPressed();
  bool have = loadGame();
  uint32_t now = nowMs();
  lastLoop = lastFrame = lastInput = lastSaveMs = now;
  battNextMs = battPctNext = 0; vbusHighSince = 0; battLowReads = battNapReads = 0; battWarned = false; blReset();
  setFur(fur);
  updateWorldState();
  dayDone = -1; onNewDay();                              // remember today without announcing it

  // woke from a nap (deep sleep): catch up the time away
#ifndef SG_TEST
  bool wokeFromNap = esp_sleep_get_wakeup_cause() != ESP_SLEEP_WAKEUP_UNDEFINED;
#else
  bool wokeFromNap = true;
#endif
  if (have && wokeFromNap && rtcMagic == 0x5147534C) {
    uint32_t e = epochNow();
    if (e > rtcEpoch && e - rtcEpoch < 60u * 86400u) catchUp(e - rtcEpoch);
    rtcMagic = 0;
    updateWorldState();
    if (stage >= 1 && !dead && !inDen()) { place = pickPlace(place); fam.place = place; sceneSeed = esp_random(); fam.sceneSeed = sceneSeed; }   // wandered off during the nap
    saveGame();
  }
  // the squirrel was dying when the power went off: it waited for you
  if (have && stage >= 1 && !dead && pet.dying) { waitedForYou = true; }

  applyRotation(desiredRot());
  applyBrightVal(briIdx);
  if (wipeAsk) { mode = M_WIPE; modeStart = now; confirmSel = 0; return; }
  restoreNestFinds();
  if (!have) { mode = M_CONFIRM; confirmStep = 10; confirmSel = 1; modeStart = now; startMusic(1); playApacheWarning(); return; }
  mode = M_SPLASH; modeStart = now;
  startMusic(1);
  playApacheWarning();                                   // every power-on and wake: the Apache warning, then the theme
}

// ============================================================ LOOP
void loop() {
#if HAS_CP_LIB
  if (IS_CARDPUTER) M5Cardputer.update(); else M5.update();
#else
  M5.update();
#endif
  uint32_t now = nowMs();
  float dt = clampf(since(now, lastLoop) / 1000.0f, 0, 0.25f);
  lastLoop = now;
  readInput(now);
  // music plays only on the title screen and the goodbye scene
  if (musicOn && musicId == 1 && mode != M_SPLASH && !(mode == M_CONFIRM && confirmStep >= 10)) stopMusic();
  if (musicOn && musicId == 2 && mode != M_DEAD) stopMusic();
  soundTick(now);

  // time runs on the main screen, in activities and in games; menus and cards pause it
  bool timeRuns = (mode == M_MAIN || mode == M_ACT || mode == M_SHAKEEV || mode == M_GAME);
  if (timeRuns) {
    advanceTime(dt);
    onNewDay();
    updateTrailEvents(now, dt);
  }
  if (waitedForYou && mode == M_MAIN && stage >= 1 && !dead && since(now, modeStart) > 1500) {
    die(hunger <= 0 ? 1 : happy <= 0 ? 2 : 4);
    waitedForYou = true;
  }
  checkDeath(now);
  if (dead && (mode == M_MAIN || mode == M_ACT || mode == M_SHAKEEV)) { mode = M_DEAD; modeStart = now; }

  switch (mode) {
    case M_MAIN:    updateMain(now, dt); break;
    case M_ACT:     if ((int32_t)(now - modeEnd) >= 0) finishAct(); break;
    case M_SHAKEEV:
      if ((int32_t)(now - modeEnd) >= 0) { if (shakeEv == 0 || shakeEv == 7) addNuts(1, false); goMain(); }
      break;
    case M_HATCH:
      if (!hatchSnd && since(now, modeStart) > 1300) { hatchSnd = true; PLAY(J_HATCH); }
      if ((int32_t)(now - modeEnd) >= 0) finishHatch();
      break;
    case M_CARD:    updateCard(now); break;
    case M_SPLASH:
      if (evAc || evAh || evBc || evBh || evTop) {
        stopMusic();
        if (!IS_CARDPUTER && !turnSet && screenMode == 0) startTurn(1);   // first time: which way is up?
        else if (dead) { mode = M_DEAD; modeStart = now; }
        else { goMain(); if (cardN > 0) { mode = M_CARD; modeStart = now; } }
      }
      break;
    case M_MENU:    updateMenu(now); break;
    case M_STATUS:  updateStatus(); break;
    case M_ABOUT:   updateAbout(now); break;
    case M_CONFIRM: updateConfirm(now); break;
    case M_WARD:    updateWard(); break;
    case M_CALIB:   updateCalib(now); break;
    case M_GAME:    gameUpdateAll(now); break;
    case M_TURN:    updateTurn(now); break;
    case M_DEAD:    updateDead(now); break;
    case M_JOURNAL: updateJournal(); break;
    case M_SECRET:  updateSecret(); break;
    case M_ROLL:    updateRoll(now); break;
    case M_WIPE:    updateWipe(); break;
    case M_LINK:    updateLink(now); break;
    default: break;
  }

  bool busy = (mode == M_ACT || mode == M_HATCH || mode == M_GAME || mode == M_CALIB || mode == M_SHAKEEV || mode == M_TURN || mode == M_ROLL);
  if (busy) lastInput = now;
  updateBrightness(now);
  updateRotation(now);
  if (since(now, lastSaveMs) > 120000 && mode == M_MAIN) saveGame();
  batteryTick(now);
  meetTick(now);                                         // MEET-UP (Bluetooth) when it's switched on
  if (since(now, lastFrame) >= FRAME_MS && !screenDark) { lastFrame = now; render(now); }   // dark screen: nothing to draw
  delay(4);
}
// ============================================================ THE APACHE WARNING (boot sound)
// Recorded by Squirrel Hunter XP. 8-bit unsigned PCM, mono, 16 kHz, 14961 bytes.
// It's a sound effect, not music: Music Off doesn't silence it, Volume 0 does.
const uint8_t APACHE_WARN[14961] PROGMEM = {
  128,128,128,128,128,128,128,128,128,128,128,128,128,128,128,128,128,128,128,128,128,128,128,128,128,128,128,128,128,128,128,128,
  128,128,128,128,128,128,128,128,128,128,128,128,128,128,128,128,128,128,128,128,128,128,128,128,128,128,128,128,128,128,128,128,
  128,128,128,128,128,128,128,128,128,128,128,128,128,128,127,131,190,185,142,97,63,66,106,174,206,184,129,71,48,73,147,204,
  203,160,111,74,60,84,150,205,200,149,84,52,61,117,189,208,175,120,80,64,75,126,192,207,165,99,57,60,94,164,209,194,
  140,86,65,74,111,172,206,182,122,67,58,83,138,197,205,161,98,65,70,101,150,195,193,146,84,52,68,115,178,207,181,118,
  70,64,90,137,182,197,162,101,56,59,102,161,202,193,140,80,59,73,118,171,199,181,122,68,53,83,139,190,201,163,97,60,
  65,99,156,194,192,142,81,55,71,118,175,204,185,123,67,62,86,136,183,196,164,100,59,62,99,153,194,194,148,81,57,78,
  121,171,195,181,124,68,56,86,137,179,194,165,103,58,68,109,159,188,188,148,86,55,72,122,168,192,182,132,72,56,88,139,
  180,191,168,109,61,58,102,159,189,189,152,90,52,68,120,173,194,182,131,73,53,80,142,185,193,168,111,62,60,103,162,193,
  184,146,86,58,72,124,179,194,177,128,72,56,87,144,190,192,165,109,63,65,103,163,194,187,150,92,56,70,119,173,194,178,
  138,80,59,85,140,184,189,166,118,70,63,103,158,190,183,152,100,62,74,124,178,192,175,136,86,60,83,142,187,192,163,116,
  67,60,101,165,198,186,151,98,61,63,116,178,199,176,132,82,55,76,137,191,194,163,114,71,59,91,158,198,189,150,101,63,
  65,111,177,200,175,131,83,63,77,132,189,197,163,113,70,60,92,153,197,185,145,94,62,67,107,170,196,175,127,81,60,80,
  133,184,191,158,114,74,66,94,151,193,187,146,99,68,70,113,169,196,172,125,82,64,82,134,188,195,160,106,70,63,97,159,
  200,188,136,83,58,69,115,178,202,175,115,69,59,80,140,195,201,157,96,62,65,97,159,203,190,137,77,61,74,119,181,206,
  176,113,64,59,85,136,193,200,159,93,57,67,98,155,198,192,140,80,58,76,118,171,201,180,125,69,62,89,137,185,196,161,
  101,63,69,107,157,196,190,143,82,58,79,125,178,199,176,115,62,56,89,144,191,202,164,97,51,61,105,166,203,195,141,71,
  47,69,123,181,206,183,120,59,51,87,145,200,209,173,100,51,59,100,160,200,197,148,79,46,71,120,180,207,187,127,59,50,
  85,142,192,204,171,104,50,58,103,158,199,196,155,86,49,73,124,176,199,186,135,73,52,90,144,188,196,166,108,54,58,106,
  163,195,192,152,89,49,67,125,179,202,184,132,67,44,79,144,193,202,174,108,52,46,97,166,205,200,155,86,40,56,119,186,
  208,189,131,64,38,70,142,198,208,174,111,51,44,91,163,206,197,156,87,43,53,111,180,208,187,133,67,39,70,136,196,204,
  174,115,55,45,88,157,200,197,159,99,49,54,108,173,203,187,144,81,47,67,130,187,201,176,125,68,46,85,153,199,194,158,
  100,53,52,105,176,205,188,139,81,45,62,131,196,209,177,119,61,43,76,154,208,205,161,95,48,43,99,179,216,195,141,76,
  42,56,122,198,215,183,120,62,42,71,148,210,210,165,102,52,47,89,170,218,202,150,84,48,56,113,190,218,186,126,66,46,
  71,136,202,208,171,111,62,54,91,162,210,199,151,92,55,63,111,181,210,186,135,79,56,76,139,197,206,167,111,67,58,94,
  162,211,200,149,89,55,61,113,185,215,188,125,71,50,75,140,206,215,170,101,55,52,90,166,218,209,149,81,50,60,113,186,
  220,191,126,66,51,71,133,202,216,174,102,56,53,89,156,213,208,153,84,51,64,107,174,210,189,127,68,55,78,131,190,210,
  174,110,61,60,92,147,197,200,157,92,57,65,104,161,202,190,135,77,56,78,125,182,205,176,113,63,58,92,149,196,203,154,
  88,51,62,109,168,205,193,134,68,48,72,129,185,208,178,108,55,49,87,148,198,204,158,84,46,58,106,168,203,195,136,69,
  47,70,126,184,208,182,113,55,52,85,146,194,203,163,90,49,60,104,160,196,190,141,73,50,77,127,177,196,178,117,62,57,
  95,146,183,191,160,100,56,68,113,164,189,184,141,80,56,81,137,179,192,170,115,63,57,99,157,189,186,151,89,51,63,119,
  176,196,184,133,71,46,76,139,189,193,167,107,54,51,94,162,196,190,151,88,50,63,119,181,201,181,134,72,51,77,140,193,
  197,169,113,62,55,96,157,196,188,155,97,55,65,112,171,191,176,137,83,57,81,137,184,189,164,122,72,63,100,159,192,182,
  152,103,66,70,120,175,193,172,132,85,58,81,139,189,191,161,114,70,59,96,162,199,188,145,94,56,61,113,180,205,181,133,
  79,54,72,137,195,202,166,111,65,52,86,154,202,192,150,94,57,59,106,178,207,183,131,80,56,72,128,190,200,164,112,67,
  58,85,148,198,194,150,96,63,65,107,168,200,179,134,86,63,77,126,183,195,163,113,76,66,93,148,192,188,146,99,69,73,
  111,170,198,178,128,83,65,78,129,183,199,163,108,70,64,93,154,201,196,146,84,58,65,113,177,208,185,122,69,55,77,133,
  195,207,168,100,57,58,89,155,204,200,146,80,53,66,110,175,208,183,121,62,57,82,134,192,206,168,99,55,62,98,152,198,
  196,150,86,57,76,117,172,201,184,127,71,60,88,134,182,198,167,108,61,67,104,157,196,194,149,84,56,74,122,174,201,181,
  123,65,53,86,139,191,205,175,107,55,56,99,161,203,203,152,79,42,63,115,178,208,192,133,62,44,75,137,194,211,178,108,
  49,50,94,156,204,202,158,83,44,64,116,179,208,192,133,64,44,80,137,191,205,176,112,52,54,98,158,197,198,160,95,49,
  65,118,173,201,187,141,75,48,80,137,184,197,175,118,62,52,100,160,197,195,157,95,48,61,118,179,202,187,136,72,43,73,
  142,195,207,177,116,55,42,88,161,207,204,163,91,39,44,106,180,211,195,141,70,34,60,131,197,209,180,117,54,38,80,158,
  208,204,159,91,41,48,107,180,211,191,140,72,41,63,130,191,203,173,117,59,42,81,151,201,198,162,103,53,53,103,173,204,
  190,145,87,48,63,124,186,203,176,126,70,50,83,155,203,200,159,101,55,49,101,174,210,190,138,77,43,59,126,198,213,181,
  119,63,42,73,151,210,210,163,97,48,45,95,180,221,199,140,73,42,54,121,198,219,183,120,61,42,69,143,212,212,167,97,
  51,48,91,170,217,201,145,81,48,60,113,187,214,185,127,69,51,72,135,199,209,170,110,62,55,90,157,209,199,154,93,56,
  62,109,178,209,184,125,74,57,87,150,206,206,155,90,53,60,105,176,215,197,131,68,47,68,129,196,219,180,107,55,51,85,
  154,210,209,157,83,49,58,104,173,216,200,135,69,49,71,124,190,214,182,110,56,53,84,144,199,207,161,91,52,64,105,162,
  202,192,138,75,56,78,126,176,199,175,115,65,60,96,147,190,195,157,94,57,68,112,164,193,185,130,72,52,78,133,182,202,
  175,109,55,53,94,156,197,202,156,83,44,56,111,171,205,194,135,63,41,69,130,187,205,181,110,52,45,86,150,195,200,159,
  87,44,57,106,170,201,194,141,70,46,70,127,179,197,178,119,58,50,86,142,186,191,165,101,55,63,108,161,188,184,146,85,
  53,77,127,174,188,173,126,70,58,92,149,184,188,161,107,60,64,112,166,191,180,142,84,53,72,131,181,193,173,120,67,52,
  92,157,197,194,162,101,53,54,103,172,200,190,145,81,46,63,127,188,203,180,127,66,49,82,153,201,197,164,102,55,54,101,
  171,205,188,146,86,52,68,123,186,200,177,130,75,57,85,146,193,193,163,114,67,64,102,163,196,184,151,100,65,74,125,180,
  196,171,131,85,64,91,147,192,189,157,113,73,67,107,168,197,181,139,96,65,76,130,188,200,168,119,75,60,87,154,202,198,
  153,98,62,60,105,175,210,189,136,80,56,69,126,193,207,173,113,68,56,84,149,203,200,154,96,60,63,101,170,207,187,133,
  78,58,71,122,184,206,173,118,71,62,85,139,192,194,155,100,67,68,102,161,199,186,137,87,65,81,123,179,196,168,114,74,
  69,95,148,192,194,150,95,64,70,108,165,201,185,131,75,60,76,128,186,206,175,109,61,56,88,148,202,205,156,84,49,60,
  103,171,210,198,136,69,49,70,123,186,212,181,113,55,53,82,142,198,204,161,88,49,60,101,163,208,198,143,72,49,72,118,
  178,204,183,120,60,54,86,137,187,199,165,103,56,66,104,157,196,191,146,82,55,76,123,171,196,177,123,67,58,93,143,189,
  198,166,103,56,62,106,162,197,194,145,79,47,72,127,183,205,183,121,58,47,87,152,201,209,168,93,39,48,102,168,206,196,
  145,70,36,62,124,187,210,189,125,56,38,79,145,201,210,175,103,44,50,100,169,207,200,152,80,41,64,122,182,207,188,135,
  65,43,79,140,191,200,172,112,55,52,101,160,197,192,154,93,49,65,120,177,198,181,133,73,47,80,145,191,198,168,112,58,
  51,100,167,204,195,153,88,46,56,120,186,209,188,131,66,36,67,142,203,210,176,108,47,35,84,166,212,205,157,86,37,44,
  107,185,215,192,136,66,35,60,135,203,213,178,113,52,38,81,158,210,200,156,89,43,49,105,180,209,190,139,76,43,64,129,
  193,206,175,122,65,49,84,155,203,196,157,99,56,56,109,176,206,183,134,79,51,71,136,199,205,166,107,61,49,88,163,211,
  201,148,87,48,54,111,190,220,192,128,66,43,63,136,207,219,176,107,52,41,79,159,218,208,154,83,45,49,100,183,220,196,
  130,67,41,60,122,200,218,179,111,57,50,79,149,210,210,161,95,55,59,100,168,212,194,142,80,55,71,121,188,211,180,120,
  70,57,86,143,198,202,160,101,61,63,102,167,208,194,136,79,56,74,128,189,213,178,114,63,54,85,148,205,211,161,90,52,
  56,101,169,215,204,141,72,44,63,118,188,220,193,121,59,45,73,139,203,218,173,97,48,50,89,159,212,208,152,77,46,59,
  109,176,214,194,127,62,47,74,130,192,211,175,103,52,54,89,148,197,202,154,86,52,69,112,168,203,190,134,72,56,82,132,
  179,199,171,109,61,60,98,150,191,194,152,87,54,71,120,171,195,182,124,67,52,84,141,186,201,168,100,50,55,101,162,198,
  198,150,77,43,60,118,177,205,191,129,61,43,75,140,192,203,175,103,50,50,96,161,198,196,152,81,43,62,115,175,196,182,
  128,63,48,80,140,182,189,164,106,56,59,103,159,190,185,154,93,58,73,123,172,187,176,133,78,57,88,142,182,186,164,115,
  66,63,106,164,189,181,146,92,56,71,129,181,193,170,123,69,53,86,154,198,195,161,102,56,54,105,173,203,187,142,82,48,
  64,125,191,205,181,129,71,49,77,146,199,200,165,109,59,53,94,165,204,191,152,91,54,62,116,181,202,177,133,79,56,80,
  138,192,193,164,115,70,63,100,160,194,182,145,100,66,75,121,177,194,168,128,84,66,89,147,191,189,152,107,72,67,107,167,
  199,179,134,87,63,73,126,186,201,169,112,71,56,85,151,204,203,156,97,58,58,98,170,209,192,136,78,54,64,119,186,209,
  176,116,67,55,78,140,200,202,158,94,57,57,92,159,206,196,144,85,56,65,107,175,206,182,125,73,60,79,131,187,199,163,
  107,65,63,94,150,196,189,145,89,64,75,116,171,195,171,117,73,65,92,141,190,195,156,97,64,70,106,163,198,189,134,77,
  58,77,126,183,206,178,113,59,56,86,147,200,207,164,89,48,56,100,165,208,198,142,71,45,65,114,181,210,189,122,58,48,
  79,137,196,211,173,101,49,57,95,158,206,202,152,78,47,67,115,174,207,190,130,63,49,82,132,186,202,174,111,57,60,98,
  152,196,199,159,95,54,71,115,167,197,185,136,74,56,87,140,186,201,172,112,60,60,106,162,199,195,151,85,49,69,125,182,
  207,189,127,61,43,84,151,203,211,174,102,43,46,98,170,209,203,153,78,37,58,122,189,215,192,131,59,40,79,149,206,211,
  176,106,46,45,98,165,206,199,155,86,42,63,122,184,206,188,137,71,44,78,142,192,203,175,120,60,51,97,160,198,193,159,
  99,54,61,118,178,201,183,136,77,45,75,141,193,199,168,112,58,47,93,167,206,199,153,90,46,53,116,188,213,190,134,67,
  38,64,142,206,213,175,107,50,38,86,169,217,205,156,86,39,45,107,189,217,193,134,69,37,58,129,201,214,178,115,54,41,
  76,154,208,202,158,93,48,51,103,176,211,191,143,82,48,62,121,189,206,178,124,69,49,79,146,199,200,162,107,59,55,98,
  169,206,188,141,85,52,62,122,189,209,176,118,66,48,80,151,209,205,159,94,53,49,95,174,217,199,138,74,42,56,118,196,
  220,185,116,56,41,69,146,212,216,165,94,48,45,89,170,222,204,144,72,43,56,113,192,221,189,121,61,45,70,134,202,212,
  168,101,54,56,90,159,208,200,148,85,53,64,109,174,209,185,130,73,57,79,132,191,205,169,107,64,61,97,155,202,196,145,
  85,54,68,116,178,207,182,119,66,53,81,141,196,210,166,96,51,54,95,161,209,205,147,75,46,61,115,181,215,193,122,58,
  44,75,137,198,213,173,98,48,50,88,156,206,208,153,79,44,61,111,176,211,194,131,62,47,72,127,186,210,180,110,56,54,
  90,144,192,199,161,93,54,65,106,161,196,192,139,76,53,79,127,173,194,173,117,64,62,98,151,187,193,155,91,54,66,116,
  166,194,185,133,71,51,81,140,187,200,175,107,55,50,95,159,196,198,154,83,42,59,116,178,201,189,133,65,44,72,137,189,
  201,176,110,52,48,91,157,197,194,159,89,48,60,113,174,198,185,136,73,49,77,133,183,193,173,119,60,55,93,153,188,187,
  158,102,59,68,116,169,191,179,144,86,58,81,136,181,187,168,123,73,60,99,156,190,184,152,102,62,69,119,177,195,178,137,
  84,56,78,140,190,197,168,118,65,53,91,161,203,195,155,94,53,58,115,183,206,182,131,73,48,71,137,198,202,169,112,62,
  53,90,162,206,196,153,98,58,65,113,180,205,180,135,81,58,76,134,191,200,168,119,74,62,94,153,196,187,150,102,67,72,
  115,174,196,173,129,87,65,85,138,188,192,156,110,73,69,103,165,200,186,138,91,65,71,121,182,204,175,119,73,57,78,139,
  198,205,165,102,63,55,90,159,207,198,145,84,54,62,108,180,210,184,121,67,54,74,134,197,209,166,100,57,56,88,154,207,
  200,148,83,55,64,105,169,206,188,131,74,54,73,121,184,202,171,111,65,62,88,141,190,194,153,95,62,71,109,165,199,182,
  132,78,64,83,129,180,197,167,108,66,65,99,152,196,193,146,83,55,71,116,175,203,185,122,62,51,79,137,193,210,173,103,
  50,54,91,154,201,203,155,80,45,59,108,173,211,195,133,63,46,76,132,192,209,178,107,49,51,90,152,202,203,154,81,43,
  66,114,173,205,191,136,65,46,76,130,183,201,174,113,57,59,101,154,196,197,161,96,52,68,117,170,198,186,137,76,51,83,
  137,186,200,174,116,58,54,98,158,197,198,156,90,46,60,117,177,208,194,141,71,41,69,135,194,211,185,117,52,40,86,156,
  205,208,168,96,40,47,102,175,211,201,147,72,35,60,129,193,213,185,122,53,39,81,153,206,207,169,97,42,46,101,170,208,
  196,149,80,39,63,124,186,203,182,128,65,45,84,152,196,196,160,104,54,55,107,169,200,187,145,85,48,65,131,188,201,174,
  120,66,46,85,156,203,198,158,95,48,47,106,183,213,194,136,70,35,55,129,201,217,183,120,55,35,70,152,210,209,165,95,
  45,40,93,176,217,199,146,79,41,53,118,197,216,184,120,59,40,70,143,203,204,162,102,52,48,89,166,209,194,146,83,49,
  58,114,184,210,182,130,75,52,75,138,199,203,166,107,62,56,96,167,208,194,142,89,56,64,115,185,212,182,123,67,48,75,
  146,206,209,160,95,55,52,95,171,221,206,146,74,42,56,118,197,223,189,118,60,44,70,138,208,219,173,99,49,48,88,167,
  220,208,147,78,50,62,110,182,219,193,129,64,47,72,134,203,216,175,106,61,58,90,148,203,205,159,93,53,63,108,176,212,
  191,133,77,61,82,128,181,204,173,114,63,58,95,157,207,202,150,86,60,75,120,172,204,189,131,71,49,74,134,197,216,175,
  102,55,57,98,157,201,208,159,85,44,54,107,178,219,199,129,59,45,74,134,187,208,182,111,54,46,83,152,211,214,160,81,
  45,64,112,169,198,192,139,73,47,68,123,187,214,183,112,54,57,96,148,182,188,160,100,57,64,108,163,197,188,136,73,55,
  85,137,178,186,166,114,67,61,98,152,189,194,155,91,51,67,122,178,196,178,127,71,52,77,136,186,203,179,116,56,46,89,
  159,202,198,155,86,47,56,110,174,201,190,138,70,41,68,134,194,205,174,110,55,50,89,156,199,197,158,92,48,55,105,173,
  205,189,139,74,49,72,128,184,197,174,121,66,53,87,147,193,193,159,100,57,66,112,169,193,178,139,88,60,78,131,182,195,
  168,116,67,61,102,163,196,184,144,92,60,66,118,179,204,183,128,70,50,78,142,198,204,167,106,58,50,89,158,206,205,160,
  91,48,56,111,183,212,187,130,69,48,68,129,193,212,182,118,58,47,85,157,208,200,152,90,54,61,104,169,205,193,142,78,
  49,72,130,190,202,168,113,66,61,92,147,191,194,159,101,60,66,114,173,200,180,131,80,60,82,134,182,193,167,116,69,57,
  94,158,201,194,143,82,51,65,115,175,202,186,134,76,49,68,131,197,215,178,107,53,47,86,153,201,202,160,92,49,53,105,
  180,215,193,128,62,44,74,134,191,200,169,111,64,60,92,152,195,190,148,92,64,77,113,156,176,166,136,98,81,91,124,161,
  175,159,125,92,87,106,134,155,157,146,123,102,98,110,136,157,158,139,113,98,106,125,143,148,142,130,116,108,112,127,144,149,
  139,120,108,110,123,136,140,137,130,123,119,118,124,133,139,137,128,121,119,123,128,130,129,130,132,135,133,124,116,115,122,131,
  138,139,134,126,118,116,121,131,139,140,132,122,118,122,129,134,134,131,128,125,123,123,127,132,134,132,128,126,127,130,129,128,
  126,127,129,130,128,127,128,130,130,129,128,128,130,130,129,128,128,129,129,129,128,128,129,130,130,129,128,129,130,130,129,128,
  128,129,130,129,128,128,129,130,130,129,128,129,130,130,129,128,128,129,129,129,128,128,129,130,129,128,128,129,129,129,128,128,
  129,129,129,128,128,128,129,129,128,128,128,129,129,128,128,128,128,128,128,128,128,128,128,128,127,127,128,128,128,128,127,127,
  128,128,127,127,127,127,128,128,127,127,127,128,128,127,127,127,128,128,127,127,127,127,127,127,126,127,127,128,127,127,127,127,
  128,127,127,127,127,127,127,127,127,127,127,127,127,127,127,128,128,127,127,127,127,127,127,127,127,127,128,128,127,127,128,128,
  128,127,127,127,127,128,127,127,127,128,128,128,128,128,129,129,128,128,128,128,128,128,128,128,129,129,129,128,128,129,129,129,
  129,128,128,129,129,128,128,129,129,130,129,129,129,129,130,129,129,129,129,129,129,129,128,129,130,130,130,129,129,130,130,129,
  129,129,129,130,129,129,129,129,130,130,129,129,130,130,130,129,129,129,129,129,129,128,129,130,130,129,129,129,130,130,129,129,
  129,129,129,128,128,128,129,129,129,129,129,129,129,129,128,128,128,128,128,128,128,128,129,129,128,128,128,128,129,128,127,128,
  128,128,128,127,127,128,128,128,128,127,128,128,128,127,127,127,127,127,126,127,127,127,127,127,127,127,127,127,127,126,126,127,
  126,126,126,126,127,127,127,127,127,127,127,126,126,126,126,126,126,126,126,126,126,127,126,126,126,127,126,126,126,126,126,126,
  126,126,125,126,127,126,126,126,126,126,126,126,126,126,126,126,126,126,126,126,126,126,126,126,127,127,126,126,126,126,126,126,
  126,126,126,127,127,126,126,127,127,127,126,126,127,127,126,127,126,127,127,127,127,127,127,127,128,127,127,127,127,127,127,127,
  127,127,127,128,127,127,128,128,128,127,127,127,128,127,127,128,127,128,128,128,128,128,128,129,128,128,128,128,128,129,128,128,
  129,129,129,129,128,129,129,129,129,129,129,129,129,129,129,129,129,130,130,129,130,130,130,130,129,130,130,130,130,130,130,130,
  131,130,130,130,130,131,130,130,130,130,130,131,130,130,131,130,130,131,130,130,131,130,130,130,130,130,131,130,130,130,130,131,
  130,130,130,130,130,130,130,129,130,130,129,130,129,129,130,129,129,130,129,130,130,129,130,130,129,130,130,129,130,129,129,130,
  129,129,129,129,128,129,128,128,129,128,128,129,128,129,129,128,128,128,128,128,128,127,128,128,128,128,128,127,128,128,128,128,
  127,128,128,127,127,128,127,128,128,127,127,127,127,128,127,127,127,127,127,127,127,127,128,127,127,127,127,127,127,127,127,127,
  126,127,127,126,127,127,127,127,127,127,127,127,127,128,126,127,128,127,127,127,127,127,127,126,127,127,127,127,127,126,127,127,
  127,127,127,127,127,128,127,127,127,127,128,127,127,128,127,127,128,127,127,127,127,128,127,127,128,127,127,128,127,127,128,128,
  127,127,128,128,128,128,128,128,128,128,128,127,128,128,128,128,128,128,128,128,128,129,128,128,128,128,128,128,128,129,129,128,
  128,128,128,128,128,129,128,128,129,128,128,128,129,128,128,128,129,129,128,129,129,128,129,129,128,129,129,128,129,129,127,129,
  129,128,129,129,128,129,128,128,130,128,127,129,128,128,129,128,129,129,127,129,129,127,129,129,127,128,128,128,129,128,126,129,
  129,127,129,128,128,128,126,128,129,126,127,130,126,127,128,127,128,127,127,129,128,126,129,128,126,129,127,127,129,127,126,129,
  127,126,130,127,128,128,126,129,128,125,128,130,125,127,129,127,129,127,127,130,126,126,130,127,126,129,127,128,130,126,128,130,
  126,128,129,127,128,127,126,131,128,123,131,130,125,128,129,128,128,125,128,131,124,127,134,125,127,130,127,128,128,125,129,129,
  123,129,129,125,131,127,130,133,127,125,133,127,120,129,126,128,128,126,135,132,125,128,135,123,125,129,126,131,122,126,133,129,
  122,133,139,128,133,128,135,124,106,122,130,119,119,153,152,138,137,139,129,102,94,134,207,195,98,37,81,150,188,162,113,85,
  94,167,205,156,75,62,117,180,189,131,85,75,111,180,192,129,68,87,147,198,158,77,64,111,174,200,155,77,67,118,183,199,
  125,62,76,137,190,184,112,59,86,146,200,178,94,56,98,164,195,159,83,63,108,174,200,142,66,66,128,185,190,130,66,73,
  133,190,183,113,61,85,150,193,169,96,59,97,163,193,154,82,58,108,177,191,136,70,66,124,183,184,121,62,72,144,197,173,
  102,56,82,156,199,165,92,59,99,174,200,148,78,59,111,183,191,131,69,64,123,190,183,113,62,76,145,198,171,99,59,87,
  159,199,153,80,59,103,174,196,139,72,65,118,186,191,124,64,69,131,190,178,106,59,81,149,198,167,91,56,95,166,197,150,
  77,60,108,176,193,135,68,67,129,189,183,115,57,75,145,196,174,101,54,87,161,196,158,84,54,103,174,194,144,74,58,117,
  183,187,130,67,68,136,193,180,115,60,77,151,196,167,99,56,88,165,197,157,91,61,107,180,193,141,78,63,121,188,186,127,
  68,68,134,195,180,118,67,80,150,197,167,104,64,91,164,197,155,91,65,107,179,195,139,78,67,120,188,188,127,72,74,136,
  194,179,111,66,84,153,201,169,99,63,94,165,200,156,89,66,109,176,193,139,76,71,127,189,187,120,63,74,138,192,175,106,
  61,88,157,198,165,94,62,102,170,196,151,81,63,116,182,193,137,72,71,133,190,181,116,61,80,152,196,169,99,56,92,167,
  195,154,85,57,108,180,192,140,72,60,123,188,185,125,66,71,142,196,174,107,59,83,160,197,158,90,56,97,174,194,142,77,
  59,114,187,190,129,71,69,132,194,178,109,60,76,148,198,166,96,60,91,165,199,153,83,59,103,175,193,136,72,65,120,186,
  187,121,65,73,136,192,174,103,59,85,153,195,162,90,62,103,171,197,147,76,61,114,179,190,131,67,68,130,189,184,117,60,
  77,146,194,173,102,58,89,158,193,158,88,59,106,175,191,141,74,62,124,188,188,127,64,66,134,191,180,118,64,78,149,194,
  167,101,57,89,164,195,155,89,61,107,179,192,139,78,67,128,192,183,120,65,73,142,197,172,104,60,84,159,199,159,89,58,
  97,173,198,146,80,63,113,184,193,133,74,71,129,191,183,116,67,81,147,200,175,104,65,93,162,201,161,90,65,105,173,195,
  142,76,67,120,184,189,126,67,76,139,195,183,113,64,88,155,196,164,90,57,99,171,199,155,82,63,117,183,195,139,72,69,
  132,189,180,116,60,80,153,198,171,101,58,95,169,196,152,83,58,112,184,193,137,71,64,130,196,186,120,62,72,145,199,175,
  106,60,85,161,200,159,90,59,101,178,199,143,78,64,119,189,190,124,66,70,135,196,178,107,61,82,153,201,166,94,61,96,
  168,199,150,78,61,109,180,196,136,71,69,127,189,186,117,61,76,143,199,180,107,61,86,152,195,164,92,60,98,166,196,153,
  82,63,110,174,189,136,72,69,128,187,185,122,66,79,145,192,173,106,60,89,159,194,160,90,58,103,174,194,146,78,62,120,
  185,187,128,64,64,132,190,178,115,64,82,155,198,165,96,57,93,171,200,154,86,60,108,180,192,135,74,65,127,194,187,122,
  67,73,140,197,175,108,65,85,156,199,159,90,60,99,172,197,145,79,64,114,183,191,128,69,69,129,193,185,117,67,82,146,
  196,171,99,62,93,161,197,155,83,63,112,178,194,136,69,67,127,189,188,121,60,72,138,191,177,106,58,85,156,197,166,93,
  58,99,169,195,151,81,61,115,180,187,131,66,66,133,191,181,117,62,77,148,193,167,100,56,89,164,195,155,87,57,103,176,
  192,141,77,62,120,186,182,121,63,67,137,196,177,111,60,76,149,196,166,100,61,89,162,194,150,86,61,103,176,191,135,74,
  64,119,186,183,120,69,77,140,194,170,99,58,84,156,199,161,89,60,99,170,198,146,77,62,112,179,190,129,67,69,127,186,
  179,112,61,81,146,193,167,94,56,93,163,195,154,81,59,109,177,194,141,71,62,121,184,188,129,66,71,136,190,179,113,62,
  83,153,193,164,97,60,100,172,194,148,80,59,115,184,188,130,68,66,134,194,180,115,62,77,151,197,165,96,57,92,170,200,
  153,85,61,110,185,196,136,73,64,124,193,188,124,68,72,138,197,177,108,63,82,153,201,166,98,66,96,166,196,149,84,67,
  113,181,193,133,73,73,130,191,185,117,66,81,146,198,175,102,61,89,158,200,164,91,63,103,172,200,151,81,64,114,179,192,
  135,72,74,134,189,182,116,61,79,145,197,182,116,67,84,142,186,167,104,65,92,155,190,161,98,69,109,170,189,145,81,67,
  120,179,183,130,72,76,138,188,175,114,63,82,152,195,169,101,57,90,164,195,157,91,61,107,178,191,140,75,62,121,186,183,
  125,68,72,140,194,173,108,60,81,155,196,159,92,57,93,168,194,146,82,60,109,182,192,135,76,69,127,191,182,117,66,76,
  142,195,169,101,63,90,160,198,157,88,62,100,169,193,143,78,65,112,179,189,131,71,71,126,186,180,113,64,81,145,193,168,
  97,60,94,161,194,154,83,62,111,178,194,139,69,64,124,186,185,121,60,73,142,194,175,104,54,85,158,194,160,88,55,103,
  176,195,147,77,60,119,185,187,130,67,67,135,191,177,114,60,78,152,197,167,101,59,91,167,196,154,88,60,107,179,190,135,
  74,65,125,192,185,122,66,71,140,198,176,109,62,82,155,200,164,95,61,96,170,198,148,82,64,112,182,191,130,72,72,131,
  193,181,112,63,80,147,200,174,102,62,91,160,199,159,87,60,102,172,198,147,78,66,119,184,192,132,70,73,133,188,178,111,
  62,87,156,199,169,95,57,96,166,193,149,78,57,111,179,191,136,69,65,131,191,185,122,61,73,142,191,172,107,60,89,164,
  197,158,90,58,104,178,193,143,77,60,118,187,186,128,68,67,136,194,174,108,63,87,164,200,154,81,54,100,178,197,138,72,
  62,119,189,189,121,63,69,135,197,179,106,59,81,153,200,166,92,60,96,167,197,149,81,66,113,178,190,130,67,68,129,189,
  184,117,62,78,143,194,173,103,60,91,159,195,160,87,58,104,172,192,144,75,64,124,187,188,126,63,71,141,194,179,112,59,
  82,156,197,167,96,53,89,163,194,158,90,60,106,177,192,143,78,64,125,189,184,125,68,73,143,196,173,108,61,84,160,199,
  162,96,62,100,176,199,149,82,61,113,186,192,132,72,68,131,195,183,116,65,79,150,203,172,100,61,92,166,202,156,86,61,
  105,178,198,141,76,68,124,190,190,125,68,76,140,197,181,110,65,91,159,200,164,88,57,100,170,197,150,78,63,118,185,195,
  136,69,68,131,191,185,120,62,76,144,194,176,108,62,92,161,193,157,87,58,107,178,194,145,76,61,122,187,188,129,67,69,
  139,193,175,109,57,78,155,197,165,96,56,94,172,200,154,86,59,109,181,188,131,69,62,127,193,184,119,63,71,142,197,172,
  103,60,85,160,199,158,89,58,96,170,195,144,78,62,112,182,187,124,67,70,132,194,180,109,61,80,148,199,170,95,57,90,
  161,199,158,86,60,102,170,195,142,73,61,114,181,191,131,69,72,130,187,178,111,61,82,148,192,166,95,58,96,166,195,153,
  80,57,109,178,194,141,71,62,124,187,186,123,61,71,143,195,175,106,56,85,161,197,161,91,56,100,173,194,146,78,58,115,
  185,190,133,71,67,134,194,181,115,61,77,153,201,169,100,60,91,168,198,150,82,57,105,180,195,138,73,63,120,190,189,125,
  68,70,137,199,182,111,63,80,151,199,166,97,66,101,172,200,149,79,64,114,183,194,133,71,70,128,191,188,119,63,76,140,
  196,178,106,62,90,159,200,165,90,58,100,169,196,149,77,63,116,182,191,132,67,68,131,189,184,119,62,79,149,196,172,100,
  55,90,163,198,161,88,57,105,176,194,144,74,60,122,189,187,125,63,69,142,197,177,108,55,77,155,198,163,92,52,89,168,
  198,155,87,59,107,182,195,139,72,59,120,189,183,119,63,70,142,198,173,103,59,84,161,202,159,87,57,98,175,200,143,75,
  60,114,187,193,125,63,65,130,196,184,110,60,80,152,202,169,92,56,92,165,200,153,78,56,105,178,199,141,71,63,120,188,
  192,127,64,72,139,196,180,106,56,83,156,198,165,89,55,100,171,195,146,75,60,119,186,191,130,62,63,132,191,178,111,54,
  75,153,201,173,101,55,91,167,195,152,82,56,111,186,195,137,70,61,128,195,186,121,62,70,144,200,175,105,57,81,161,202,
  162,92,57,97,175,198,146,79,61,115,188,190,126,67,68,134,196,181,112,63,80,153,204,172,97,58,89,164,201,156,84,59,
  106,180,201,145,76,65,119,186,190,127,67,74,139,195,180,109,59,84,155,199,167,92,56,98,171,202,159,83,56,106,176,196,
  145,75,64,123,186,188,127,62,69,140,193,178,109,54,82,159,198,167,96,55,98,173,197,154,79,54,114,186,192,138,68,60,
  131,195,189,124,58,70,149,198,171,103,53,85,168,201,160,87,50,98,180,197,143,74,54,116,189,192,132,67,63,135,201,183,
  112,55,72,151,200,167,95,55,91,173,203,150,77,56,111,188,197,130,64,63,130,198,188,112,53,71,147,203,174,94,48,81,
  159,203,162,83,55,103,179,201,143,68,59,123,192,194,124,57,66,138,199,184,109,54,80,157,205,175,95,51,91,169,202,158,
  78,51,108,183,198,139,66,60,130,197,190,120,54,69,148,202,177,102,50,82,167,206,165,87,50,99,182,205,150,74,53,116,
  193,196,130,63,62,137,204,185,109,54,76,159,209,170,91,50,90,175,208,153,76,52,107,192,207,140,67,58,123,199,196,120,
  58,66,140,206,183,104,56,81,159,210,169,88,54,95,174,206,149,71,56,112,191,206,136,64,63,127,198,194,116,54,71,146,
  207,184,100,52,84,161,208,167,84,51,98,175,204,149,69,53,114,189,200,133,61,61,130,197,191,117,53,70,147,203,178,99,
  49,83,164,203,159,79,47,103,186,203,143,65,52,122,197,193,121,53,60,141,206,184,106,48,72,158,207,167,88,45,87,175,
  205,148,72,49,110,193,197,125,56,56,132,204,185,106,50,70,154,212,173,90,49,86,172,212,155,74,48,100,186,207,138,62,
  55,121,198,195,115,52,66,141,204,180,96,48,80,161,209,165,79,48,96,176,206,147,67,52,112,189,199,129,57,60,132,200,
  190,110,50,73,153,206,175,90,44,86,169,206,159,75,47,104,185,204,145,66,52,117,190,196,132,58,55,120,180,177,138,117,
  125,141,133,109,100,119,144,149,129,106,107,126,147,148,128,108,110,130,150,149,128,108,110,131,151,148,127,110,112,125,135,137,
  134,132,131,131,130,129,129,130,129,129,129,129,129,130,131,131,130,129,130,131,130,130,129,129,130,131,130,129,129,131,131,131,
  130,129,130,131,131,130,129,129,130,131,130,130,130,130,131,131,130,130,131,130,130,129,129,130,130,130,129,130,130,130,130,129,
  129,130,130,130,128,129,130,130,130,129,128,129,130,130,129,129,128,129,130,129,128,128,128,129,129,129,128,128,129,129,129,128,
  128,129,129,128,127,127,128,128,128,127,127,129,129,128,127,127,128,129,128,127,127,128,128,128,127,127,128,128,128,127,127,127,
  128,128,127,127,127,127,127,127,128,127,127,128,128,127,127,126,127,128,127,127,127,127,128,128,127,127,127,127,128,127,126,127,
  129,128,127,127,127,128,128,127,127,127,127,128,127,127,127,128,128,128,128,127,127,128,128,128,127,127,127,128,129,127,126,128,
  128,128,128,127,127,130,128,127,126,126,128,129,127,126,128,129,129,129,127,127,129,130,128,126,127,128,129,128,127,126,129,130,
  129,128,127,127,130,129,127,126,127,128,130,128,126,127,130,130,130,127,126,129,131,128,126,125,127,130,130,127,126,128,131,131,
  129,126,128,131,131,127,125,126,129,131,129,125,127,131,132,131,127,126,130,132,130,126,124,127,131,131,126,125,128,132,133,129,
  125,127,132,132,127,123,124,129,131,128,124,125,131,134,130,125,125,130,133,129,123,122,127,131,129,124,123,127,133,132,127,124,
  127,131,131,126,121,123,128,130,128,123,123,129,134,131,125,124,128,134,132,123,119,125,131,131,125,120,125,135,136,127,122,126,
  133,135,126,117,122,131,133,126,120,123,133,138,130,123,125,131,135,131,121,119,128,132,129,124,122,127,136,135,127,124,127,131,
  134,128,118,121,129,132,129,122,120,130,140,134,124,122,129,137,136,120,114,125,135,133,123,116,124,141,141,125,119,126,136,138,
  125,112,120,135,134,125,118,120,136,143,131,121,126,133,138,133,120,117,129,134,130,125,120,124,138,138,127,122,124,130,137,129,
  113,116,131,135,132,122,118,136,156,149,135,134,137,130,101,117,166,190,205,194,148,72,17,31,139,230,228,170,89,26,33,105,
  183,220,205,159,92,37,20,90,207,245,204,123,50,36,73,150,206,202,166,121,83,67,80,149,208,203,152,84,50,65,122,182,
  199,176,139,91,62,64,114,189,209,173,109,60,55,96,161,199,191,155,106,65,60,95,164,204,187,136,77,49,67,131,192,202,
  169,121,78,60,79,137,196,201,161,100,55,53,103,179,210,185,135,90,63,66,110,180,208,179,117,63,51,80,152,205,196,148,
  97,69,64,93,159,207,191,133,72,53,70,122,191,208,171,110,70,65,86,137,193,200,155,91,55,65,103,168,207,189,130,76,
  62,80,121,173,200,175,116,62,54,85,143,198,201,153,90,62,71,110,159,195,186,134,75,51,75,129,186,205,173,109,64,61,
  91,144,188,197,156,94,56,63,107,167,202,189,133,73,59,77,126,179,200,174,112,64,58,90,147,196,202,160,92,60,71,108,
  163,196,189,136,76,56,78,125,178,202,179,116,62,65,98,148,188,196,160,95,57,67,112,162,194,188,140,77,58,87,135,179,
  195,176,120,68,60,97,149,185,195,164,103,58,69,114,165,191,187,145,83,56,76,133,179,195,178,125,68,55,91,149,189,194,
  164,102,59,62,109,169,194,187,145,85,56,77,132,183,193,172,118,67,61,93,154,191,189,158,100,58,65,111,170,196,183,141,
  82,58,78,131,183,193,173,123,69,55,88,144,187,189,163,109,61,65,107,164,188,178,144,91,59,75,127,175,188,169,128,75,
  59,91,149,188,184,157,110,67,62,106,164,192,178,141,89,55,71,128,184,194,170,124,75,53,79,145,191,190,156,106,62,56,
  98,165,196,180,141,89,59,66,119,181,197,172,126,78,57,79,140,194,191,156,106,68,64,96,161,199,184,140,90,59,69,118,
  179,197,168,121,74,60,80,136,188,191,154,104,66,64,101,160,194,178,139,93,66,75,119,176,196,171,124,83,64,86,140,188,
  190,151,105,70,69,103,164,199,185,135,87,64,73,125,184,202,168,111,68,60,86,146,197,195,150,90,63,65,105,171,206,187,
  130,78,61,77,125,187,205,171,108,66,66,92,151,201,200,150,87,59,71,107,167,205,187,131,72,61,81,124,181,204,174,112,
  66,65,95,144,193,198,159,98,62,74,110,164,198,188,136,80,63,86,132,180,201,174,116,67,66,100,153,195,196,154,88,56,
  69,114,170,204,192,136,72,52,80,134,190,207,177,108,55,55,92,153,199,203,158,89,49,66,113,176,211,198,143,72,50,75,
  127,184,205,180,116,57,54,92,148,200,203,164,92,47,63,110,168,203,194,142,73,46,77,128,181,202,181,123,60,54,94,149,
  190,197,165,104,55,64,114,166,196,185,141,77,47,76,132,182,197,177,122,64,49,90,152,194,198,163,100,48,54,107,171,202,
  194,145,77,41,63,129,189,208,183,124,58,40,81,153,203,204,168,98,45,45,101,173,209,197,148,80,40,61,124,190,207,183,
  126,61,41,75,146,200,204,166,102,47,48,99,169,208,195,152,84,45,60,121,184,206,185,134,73,45,76,141,195,201,172,116,
  60,51,94,162,200,195,156,98,51,58,117,181,204,182,134,75,46,71,141,197,203,170,113,61,45,90,166,210,199,154,91,47,
  51,110,187,213,191,132,70,39,62,138,205,213,173,111,55,42,80,161,214,205,156,89,48,48,102,183,217,193,137,73,43,59,
  124,200,215,181,118,61,45,75,149,210,207,159,95,49,51,95,169,210,193,143,82,51,62,120,188,209,177,121,68,50,77,140,
  199,201,162,104,60,57,98,167,205,189,138,85,53,65,120,188,209,176,116,64,49,75,144,202,205,157,93,53,52,97,170,215,
  195,135,70,45,59,118,193,217,182,111,58,46,75,143,206,210,160,91,50,53,90,165,213,200,138,71,47,62,114,184,216,184,
  117,59,51,77,135,195,204,162,93,54,60,98,158,205,198,145,81,53,70,113,173,204,184,126,69,55,79,129,184,203,167,106,
  61,61,97,152,199,198,150,85,55,69,118,174,207,187,123,66,51,81,137,190,207,171,101,53,55,96,159,201,203,149,79,47,
  63,115,177,209,191,125,61,48,77,138,191,208,175,104,54,55,95,157,203,204,156,83,49,66,114,175,205,194,132,67,51,80,
  133,184,202,175,111,57,61,101,156,193,196,157,90,56,74,122,169,194,185,138,77,58,89,141,183,194,173,115,66,65,109,163,
  192,190,151,91,55,75,130,180,194,178,127,69,54,88,152,193,198,168,106,56,56,106,169,198,187,145,80,48,67,128,186,199,
  179,124,67,51,86,152,198,196,164,104,57,59,104,171,201,188,146,86,53,70,125,181,197,176,131,72,54,83,142,187,187,161,
  111,64,62,105,162,191,179,147,96,60,75,126,179,190,169,130,81,61,88,147,188,186,154,109,66,62,104,166,195,179,140,90,
  59,68,126,184,199,170,120,72,51,79,145,198,197,160,105,62,55,96,168,203,188,139,86,53,61,114,182,203,174,123,71,53,
  74,140,198,200,160,104,63,57,94,160,203,186,140,87,57,65,110,177,202,176,124,76,58,80,135,189,196,159,110,70,65,96,
  156,196,185,140,93,67,74,117,173,197,171,123,81,66,86,138,190,194,157,104,71,66,98,157,197,188,138,87,62,73,119,182,
  205,178,115,67,57,82,144,198,205,159,94,57,61,100,166,209,194,138,74,54,68,118,184,210,181,114,61,55,83,141,199,203,
  158,90,54,66,103,165,207,195,138,73,54,77,123,178,205,179,121,66,63,93,143,192,200,162,98,60,70,108,159,196,190,142,
  82,58,82,128,180,201,178,118,64,59,94,148,192,199,158,93,52,64,109,166,204,197,146,76,49,72,128,185,209,185,118,53,
  45,84,145,197,206,169,96,45,53,100,166,206,201,147,74,41,66,120,183,207,185,123,55,46,84,146,197,205,168,97,45,54,
  103,163,203,195,149,77,43,70,124,179,201,184,129,66,47,87,143,189,197,168,109,53,56,104,161,194,190,150,88,48,68,128,
  180,200,181,129,67,45,83,148,194,199,167,104,51,49,104,171,206,198,151,84,40,57,122,189,211,190,131,61,34,68,144,201,
  210,175,108,46,39,90,167,211,201,155,84,40,51,116,189,213,188,129,63,38,72,143,203,207,172,109,52,46,92,164,204,194,
  150,88,45,56,114,181,207,186,139,77,48,73,139,195,204,173,120,66,50,90,158,203,195,156,100,56,61,116,186,209,186,134,
  78,47,69,138,200,208,169,110,57,46,86,165,214,204,156,91,49,49,108,186,219,193,134,70,41,62,135,209,217,177,107,54,
  42,79,161,216,209,156,90,46,49,99,182,220,196,135,70,45,61,126,200,217,178,114,59,48,79,147,208,205,160,96,54,55,
  96,168,210,195,142,83,52,66,117,186,210,180,125,69,53,77,141,199,202,157,97,59,64,112,179,212,185,122,66,50,74,136,
  200,212,168,96,51,49,91,161,213,206,146,76,45,60,112,183,215,189,119,58,46,73,134,197,215,172,100,51,54,90,155,208,
  204,150,77,48,62,109,172,209,191,127,65,51,80,130,185,203,171,106,60,62,98,151,191,194,149,88,57,74,119,170,199,182,
  128,71,58,86,139,182,197,165,101,57,60,104,159,198,197,148,79,48,69,124,181,206,189,123,60,45,80,143,193,208,174,101,
  47,51,97,163,202,203,155,80,45,61,118,178,206,190,130,63,47,78,139,193,205,179,109,54,55,97,157,195,196,157,90,50,
  67,114,170,195,187,141,76,56,83,137,181,193,174,121,66,61,101,154,188,187,159,100,61,72,121,172,192,182,140,84,56,85,
  141,185,191,168,117,65,57,98,160,192,189,153,94,55,66,123,182,202,184,137,74,47,72,137,192,199,174,115,60,47,89,159,
  201,196,159,95,51,58,112,181,203,184,136,74,47,69,132,192,200,170,116,62,52,87,153,197,189,156,100,59,62,109,170,196,
  178,139,86,56,74,126,182,190,167,125,76,60,91,150,190,184,150,106,66,68,112,169,193,172,134,88,62,76,132,183,191,160,
  115,75,61,94,155,197,186,143,93,61,63,112,179,203,178,124,76,54,72,135,195,204,164,106,62,55,87,158,204,194,144,86,
  56,62,110,178,207,180,125,73,55,73,130,193,202,164,104,63,59,89,151,201,195,148,93,61,68,105,167,199,179,129,80,63,
  79,128,183,200,165,112,72,68,97,150,193,188,144,91,68,77,118,173,200,179,123,77,63,84,134,188,200,164,103,64,64,96,
  158,201,198,146,83,55,67,114,178,212,188,123,62,51,76,135,196,212,175,102,55,56,92,155,206,205,154,82,49,65,108,174,
  209,192,129,65,51,78,130,191,212,179,111,55,58,92,148,198,202,160,89,52,67,109,164,201,190,140,77,56,84,129,182,201,
  177,117,64,62,98,148,189,194,156,96,57,73,116,168,200,189,141,77,54,80,134,183,203,177,114,58,53,96,155,199,200,159,
  88,46,61,116,180,211,197,135,62,36,70,133,191,207,178,110,46,43,87,156,203,206,164,89,39,51,107,174,211,198,145,68,
  38,69,131,192,208,182,118,54,44,88,151,199,202,167,101,46,55,105,167,200,191,147,81,45,71,130,181,199,177,128,66,49,
  88,149,192,193,163,103,54,55,109,171,200,188,144,84,46,68,132,190,204,180,124,64,43,81,155,202,205,165,101,46,43,100,
  176,214,199,148,76,35,51,123,195,216,189,126,59,33,69,147,208,210,172,103,46,41,91,174,215,203,152,82,40,52,116,190,
  213,184,128,63,41,70,143,202,206,171,110,56,47,92,164,208,196,154,94,52,60,116,185,206,182,132,77,50,76,143,198,202,
  163,110,62,55,98,171,210,192,141,84,51,60,122,192,214,180,120,65,46,75,150,213,214,167,97,51,46,92,174,221,206,146,
  78,42,52,113,195,222,188,121,60,43,66,139,208,216,168,98,49,44,83,160,218,205,149,81,48,58,107,182,217,192,129,71,
  50,72,128,195,209,172,111,61,57,87,152,204,201,152,91,56,64,108,170,205,184,131,75,55,75,129,190,205,168,104,61,57,
  94,155,204,200,147,84,50,61,108,176,212,191,124,64,46,69,129,192,215,176,104,50,45,81,149,207,211,160,84,44,50,98,
  169,215,201,136,66,40,61,117,187,215,186,113,54,46,76,139,198,211,164,91,46,54,95,160,207,199,143,71,46,65,114,174,
  205,184,121,63,54,86,137,189,202,168,102,57,64,103,156,193,193,144,83,54,75,122,172,199,180,123,66,57,92,147,186,196,
  160,95,55,62,111,166,199,193,140,73,47,73,132,186,205,185,117,57,46,85,150,197,207,170,97,47,55,105,171,205,199,147,
  75,47,69,129,186,205,184,122,59,49,86,148,194,197,166,97,52,61,109,167,192,185,143,82,54,79,132,182,194,178,130,73,
  63,97,152,186,188,163,110,65,69,115,167,191,182,148,91,61,80,136,183,191,171,124,73,58,97,159,195,188,153,98,57,64,
  118,182,203,185,136,78,50,72,140,194,201,170,115,61,50,88,160,204,198,161,100,55,55,106,176,205,187,141,82,49,66,125,
  190,202,176,124,68,52,82,148,197,194,158,106,61,61,102,167,198,181,142,90,60,74,126,180,192,165,123,79,63,92,147,190,
  184,149,105,70,70,112,171,194,174,129,88,63,80,134,187,195,159,110,71,62,92,156,199,191,143,90,60,63,113,181,211,185,
  128,74,53,70,131,196,207,170,107,63,54,85,152,204,199,150,91,57,62,103,174,209,187,129,73,54,68,122,188,209,176,116,
  67,57,81,139,198,201,160,98,63,65,100,161,200,188,138,84,60,75,118,177,200,173,119,73,66,91,144,189,191,149,94,66,
  75,114,168,200,183,130,77,64,84,133,185,201,169,106,65,64,98,154,201,200,152,84,53,68,112,177,211,195,131,65,48,73,
  131,191,212,178,108,52,52,85,147,202,208,164,88,48,60,104,169,211,200,143,71,47,73,123,187,211,185,118,57,53,87,143,
  195,206,166,96,48,62,103,159,199,194,148,79,51,74,122,175,203,185,130,68,55,89,138,185,195,165,104,56,65,109,162,196,
  192,145,82,50,76,130,181,200,177,119,59,50,89,151,196,202,162,91,42,53,112,177,210,196,140,65,33,63,129,191,208,183,
  115,49,36,82,153,205,207,165,92,38,50,107,179,211,197,143,69,34,62,127,188,206,180,121,55,41,85,151,199,200,167,102,
  48,50,104,167,201,192,151,87,45,65,124,181,198,179,132,72,47,81,147,193,196,163,107,54,50,102,168,201,187,144,82,45,
  60,127,190,207,181,124,65,40,77,152,207,207,167,101,47,42,96,178,216,201,145,76,37,53,125,199,218,186,125,58,36,67,
  148,211,212,170,102,49,40,88,168,217,202,153,84,42,51,110,187,213,187,130,69,44,70,139,201,209,172,116,61,50,85,157,
  206,198,156,97,55,57,109,177,208,186,139,82,52,70,132,196,204,171,116,67,52,86,158,207,200,152,93,53,58,111,186,216,
  189,130,72,47,64,133,202,217,175,107,55,44,80,158,217,210,157,85,44,48,101,184,223,199,133,68,42,60,125,202,222,181,
  109,52,44,76,152,215,213,160,89,48,52,95,169,216,197,138,73,50,67,119,188,211,180,117,65,53,80,138,197,204,162,101,
  59,63,99,161,204,193,141,83,57,73,122,180,206,175,116,65,55,86,144,197,201,155,89,55,60,106,168,210,196,133,70,46,
  68,123,188,214,184,111,55,47,80,146,202,213,163,87,44,53,101,168,212,201,140,67,43,62,118,184,214,189,117,55,46,80,
  141,198,210,170,95,48,55,94,157,203,204,150,80,48,67,114,170,202,187,131,68,55,82,133,182,201,173,108,60,62,101,151,
  189,191,151,89,58,77,124,172,195,182,126,69,55,87,142,184,197,167,104,56,62,109,168,199,197,148,79,48,68,128,183,205,
  186,123,59,45,83,149,196,202,171,101,50,53,102,168,202,198,151,81,45,66,123,184,202,186,130,65,50,82,146,193,199,169,
  107,56,59,103,162,195,189,154,89,53,70,122,177,192,180,135,79,58,88,143,186,189,167,118,67,64,105,162,189,182,151,98,
  60,72,126,177,191,171,130,78,58,87,147,190,190,161,110,65,57,103,166,197,185,145,89,51,62,120,185,202,178,125,68,47,
  76,147,198,197,158,101,53,50,95,168,204,186,142,82,50,61,119,186,204,176,125,72,53,79,141,195,194,159,106,62,58,96,
  161,198,185,143,94,60,69,117,175,195,168,126,79,62,85,141,187,187,151,106,71,67,105,162,194,176,132,88,65,78,129,185,
  197,164,112,75,62,89,150,197,195,148,93,60,61,102,170,207,190,134,79,55,65,120,186,210,176,114,65,53,77,142,201,203,
  157,91,56,58,97,167,210,194,136,75,52,67,116,185,211,181,117,64,56,78,135,193,205,165,103,60,61,92,152,201,193,146,
  85,60,72,111,168,199,181,126,76,63,87,135,188,198,163,105,68,72,103,157,195,190,141,86,63,79,124,178,203,177,117,65,
  61,90,146,195,202,161,91,53,61,105,167,210,201,145,74,48,70,120,183,210,189,122,58,48,79,140,198,212,173,100,49,59,
  101,165,209,202,151,75,45,67,119,182,211,187,123,57,50,88,143,195,205,173,103,49,57,101,158,198,195,150,84,51,77,127,
  178,202,185,133,69,55,89,144,188,198,168,108,58,61,108,162,198,192,151,85,49,70,126,180,202,184,126,64,45,84,147,196,
  206,174,108,49,48,97,166,207,205,157,82,38,55,118,183,212,194,137,63,35,68,137,198,211,181,111,48,39,89,162,209,205,
  160,87,37,53,113,184,212,194,138,66,36,66,134,194,208,179,118,54,43,88,156,201,197,161,97,48,57,116,178,202,184,137,
  78,47,75,138,191,199,172,119,63,50,93,163,201,194,152,94,51,58,119,185,208,184,132,70,42,69,146,206,211,172,105,50,
  38,86,168,218,207,158,88,41,45,107,188,217,195,135,69,37,59,134,205,216,179,116,56,42,78,161,216,208,159,89,45,49,
  102,178,213,189,137,76,45,62,125,195,209,177,117,63,48,80,150,205,203,160,104,59,58,101,172,209,190,141,82,54,69,129,
  193,209,173,117,70,54,83,149,206,204,157,93,52,53,104,179,215,191,128,72,48,65,128,201,221,181,109,51,41,77,156,216,
  213,156,85,46,49,96,173,220,201,138,67,40,58,120,197,219,181,109,57,48,76,140,204,211,164,93,46,51,93,166,214,200,
  140,76,51,65,111,174,209,185,126,64,49,76,135,196,205,164,100,61,63,97,149,194,192,144,83,51,67,118,181,208,179,115,
  65,59,89,141,188,202,162,97,51,52,95,163,211,201,139,71,48,69,122,178,209,190,121,57,40,71,138,202,215,170,90,44,
  53,98,161,200,202,150,78,43,57,111,183,219,194,122,55,49,82,140,186,200,173,105,54,51,90,153,206,206,153,79,48,73,
  120,168,188,180,134,75,55,82,135,184,200,169,106,58,65,109,161,186,182,146,89,59,75,125,174,198,182,127,68,54,92,152,
  193,193,160,100,58,60,104,164,200,200,155,86,46,63,123,187,207,186,126,64,47,78,144,194,203,174,107,52,49,97,168,208,
  197,150,82,49,65,121,185,205,186,131,68,47,76,139,197,205,173,110,58,57,96,159,198,192,155,94,55,66,115,174,200,183,
  136,76,56,85,141,187,191,164,117,71,63,101,158,195,187,147,90,57,75,131,184,196,168,120,73,56,85,149,197,200,160,98,
  54,56,104,173,207,191,140,78,47,60,119,185,211,188,127,64,43,75,145,203,204,162,98,52,50,91,161,208,202,154,85,45,
  58,115,186,210,180,122,66,51,75,133,191,204,173,110,57,53,95,161,202,190,143,87,58,71,115,171,197,181,133,77,56,84,
  142,191,195,159,105,65,65,103,158,192,185,145,91,57,68,122,183,204,175,114,62,52,84,144,193,199,166,106,58,51,93,165,
  212,204,147,77,44,60,116,181,207,188,129,66,45,71,141,204,211,167,94,47,53,99,165,202,190,145,86,57,71,119,178,199,
  175,122,74,66,91,134,170,175,155,118,86,83,104,143,172,171,145,108,86,95,119,146,159,154,137,113,98,102,122,148,161,152,
  128,104,100,115,135,148,147,138,124,112,109,119,137,149,148,132,114,108,116,131,140,140,135,128,122,119,121,129,138,141,135,125,
  120,121,127,131,130,130,132,135,136,130,121,115,119,127,136,140,138,131,122,117,118,126,136,141,137,128,119,119,125,132,135,133,
  130,126,124,122,124,129,133,133,130,127,126,128,129,128,126,126,127,129,128,126,126,128,129,129,127,127,128,129,129,127,126,127,
  128,128,127,126,127,128,128,128,127,127,128,128,128,127,126,127,128,128,127,127,127,128,128,128,127,127,128,128,128,127,127,127,
  128,128,127,127,127,128,128,127,127,128,128,128,127,127,127,128,128,127,127,127,128,128,128,127,128,128,128,128,128,128,128,128,
  128,128,127,128,128,128,128,128,128,128,128,128,128,128,128,129,129,128,128,128,128,129,128,128,128,128,129,128,128,128,129,129,
  129,128,128,128,129,129,128,128,129,129,129,129,128,129,129,129,129,128,128,129,129,129,128,129,129,129,129,129,129,129,130,129,
  129,129,129,129,129,129,129,129,129,130,129,129,129,129,130,129,129,129,129,129,129,129,129,129,130,130,129,129,129,130,130,129,
  128,129,129,129,129,128,129,129,130,129,129,129,129,130,129,128,128,128,129,129,128,128,129,129,129,129,128,129,129,129,128,128,
  128,128,128,128,127,128,128,129,129,128,128,128,129,128,128,127,128,128,128,127,127,127,128,128,128,128,128,128,128,127,127,127,
  127,128,127,126,127,128,128,128,127,127,128,128,127,127,127,127,127,127,126,127,127,128,128,127,127,127,127,128,127,127,127,127,
  127,127,126,126,127,128,127,127,127,127,128,127,127,127,127,127,127,126,126,127,127,128,127,127,127,128,128,127,127,127,127,127,
  127,127,127,127,128,127,127,127,127,128,128,127,127,127,127,127,127,126,127,127,127,127,127,127,128,128,127,127,127,127,127,127,
  127,127,127,128,128,127,128,128,128,128,127,127,128,128,128,128,127,128,128,128,128,128,128,128,129,128,128,128,128,128,128,128,
  128,129,129,129,129,129,129,129,129,129,128,129,129,129,129,129,129,129,130,129,129,130,130,130,129,129,129,129,129,129,129,129,
  130,130,130,130,130,130,130,130,130,129,129,130,130,129,129,129,130,130,130,129,130,130,130,130,129,129,130,129,129,129,129,129,
  130,129,129,129,129,130,129,129,129,129,129,129,128,128,129,129,129,129,128,129,129,128,129,128,128,129,128,128,128,128,128,129,
  128,128,128,128,128,128,128,127,128,128,128,128,127,128,128,128,128,127,127,128,128,127,127,127,127,128,127,127,127,127,127,128,
  127,127,128,127,127,127,127,127,127,127,127,127,127,127,127,127,127,127,127,128,127,127,127,127,127,127,126,127,127,127,127,127,
  127,127,127,127,127,127,127,128,127,126,127,127,127,128,127,127,127,127,127,127,126,127,128,127,127,127,127,127,128,127,127,127,
  127,128,127,127,128,127,127,128,127,127,128,127,127,128,127,127,128,127,127,128,127,128,128,127,128,128,127,128,127,127,128,127,
  127,128,127,127,128,127,128,128,127,128,128,127,128,128,127,128,128,127,128,128,128,128,128,127,128,128,128,128,128,128,128,128,
  128,128,128,128,129,128,128,128,128,129,128,128,129,128,128,129,128,128,129,128,129,129,128,128,129,128,128,129,128,128,129,128,
  129,129,128,129,129,128,129,129,129,129,128,128,129,128,128,129,128,128,129,129,129,128,128,129,129,128,128,128,128,129,128,128,
  128,128,128,129,128,128,128,128,128,128,128,128,128,128,128,128,128,128,128,128,128,128,128,128,128,128,127,128,128,128,127,128,
  128,128,128,128,128,128,127,128,128,127,127,128,127,127,127,127,128,127,127,128,127,127,128,128,127,127,127,128,128,126,127,128,
  127,127,128,128,128,127,127,129,127,126,128,128,127,128,128,128,128,127,128,129,127,127,128,127,128,128,127,128,128,126,129,129,
  127,128,128,128,128,127,128,129,127,127,130,128,127,129,128,129,128,127,129,129,126,129,130,126,129,128,127,129,128,127,130,129,
  127,130,128,129,130,126,129,130,126,128,131,127,127,130,128,130,128,128,131,129,126,131,129,126,130,129,128,131,128,128,132,128,
  128,130,128,130,129,126,131,131,125,130,133,127,129,131,129,129,127,128,132,126,125,134,129,127,132,129,129,130,127,129,131,125,
  128,131,126,130,129,129,134,130,125,131,131,121,128,128,128,129,126,134,134,127,127,136,126,122,130,125,131,124,124,133,131,123,
  128,140,129,131,129,132,129,107,116,129,122,115,146,156,138,136,137,133,107,92,118,193,206,121,41,64,133,183,171,121,89,84,
  147,202,170,89,56,100,165,192,144,90,73,95,164,194,145,73,75,130,188,173,90,58,96,159,196,168,90,60,102,166,200,143,
  68,64,119,178,189,129,62,73,130,189,188,110,54,82,149,191,170,96,58,93,157,199,158,77,57,110,174,193,145,73,63,117,
  179,190,129,66,73,134,187,180,112,59,83,149,191,167,96,55,91,163,194,151,81,60,108,173,190,138,71,63,125,191,185,119,
  62,70,139,197,179,109,61,85,159,202,165,93,58,96,171,199,149,81,61,108,181,194,132,71,69,129,193,185,117,65,77,144,
  199,171,97,60,90,161,201,159,87,63,104,176,201,144,76,64,116,184,191,126,66,74,135,195,184,110,60,84,153,199,169,94,
  59,96,165,199,155,82,62,115,182,195,136,67,67,130,193,189,121,61,76,148,197,175,103,56,90,163,199,162,90,57,102,174,
  195,149,80,62,120,187,191,133,70,67,135,194,181,116,61,76,150,198,171,106,63,91,167,198,157,91,60,104,177,193,142,79,
  61,115,186,189,132,74,69,131,192,178,116,67,77,146,195,167,102,64,91,164,197,154,87,62,102,174,194,141,79,66,117,184,
  187,125,70,73,134,194,180,112,63,79,146,197,169,100,63,93,160,194,153,85,64,109,177,192,136,69,63,120,183,184,122,65,
  75,139,193,177,108,61,87,155,195,165,94,59,99,169,196,153,83,63,116,181,189,133,68,68,135,192,181,115,59,78,151,196,
  169,99,56,91,167,196,155,86,56,105,178,193,142,77,63,124,190,185,124,66,71,143,196,172,105,59,82,159,198,158,90,57,
  98,175,197,146,81,63,115,186,190,127,67,67,131,195,181,112,64,80,150,200,170,98,60,89,161,198,154,85,61,105,176,196,
  140,75,67,121,186,187,122,65,75,138,193,177,107,63,90,158,199,165,91,59,100,168,196,150,79,62,115,182,194,136,70,69,
  131,190,185,120,63,77,145,193,173,105,61,92,163,195,158,88,59,108,179,195,145,76,59,118,184,190,135,72,69,133,190,179,
  117,62,76,148,195,169,103,61,91,166,196,154,89,63,110,182,192,136,74,64,124,190,183,119,64,71,140,197,173,103,58,82,
  156,199,160,91,59,96,170,198,148,82,65,111,180,190,130,72,70,128,192,186,118,67,80,144,197,174,102,63,90,156,195,156,
  86,61,103,170,193,141,73,65,121,185,191,128,66,74,137,190,176,104,55,82,154,198,168,94,57,98,169,197,154,81,60,113,
  178,187,131,66,66,134,192,181,116,60,78,152,195,165,96,55,93,170,197,151,82,57,110,185,194,136,70,62,126,193,185,121,
  65,72,143,197,172,104,60,85,162,202,159,89,60,101,177,197,141,75,63,117,187,190,124,66,72,136,196,181,109,62,83,152,
  200,167,93,59,94,166,200,154,82,64,111,179,195,136,69,67,127,192,192,125,66,76,137,191,178,109,61,85,152,196,169,97,
  61,96,162,193,152,83,63,113,178,192,139,74,70,129,187,184,122,65,76,143,192,173,106,59,88,160,196,161,92,59,103,175,
  193,144,75,56,114,182,186,130,71,70,137,194,177,111,60,78,154,200,168,99,59,91,166,196,150,84,60,108,183,195,137,74,
  64,121,189,186,123,69,74,138,195,173,103,60,84,155,198,159,89,60,97,169,196,144,76,62,111,181,192,132,72,71,128,189,
  182,113,63,80,145,194,168,95,59,95,164,196,152,79,60,110,177,194,137,68,62,120,183,186,122,62,72,139,193,178,108,58,
  84,154,195,165,94,58,98,168,191,146,77,58,115,183,189,134,70,67,131,189,178,115,60,75,148,195,169,102,59,88,163,196,
  157,90,59,103,176,191,137,73,60,120,190,189,128,69,67,133,194,180,116,67,79,148,195,166,100,63,91,164,197,153,87,63,
  105,177,194,138,78,71,126,190,185,117,64,75,142,199,178,106,63,88,157,201,165,92,62,100,169,198,149,80,65,114,179,190,
  132,70,73,133,190,182,113,61,82,150,196,171,99,60,96,167,199,160,87,60,107,176,196,148,79,65,122,185,189,132,70,73,
  139,191,177,113,64,87,159,197,164,95,58,99,174,195,147,80,60,117,187,191,132,70,67,134,194,178,112,61,78,153,201,168,
  98,60,93,171,201,152,83,59,106,181,196,139,75,64,119,188,187,122,66,70,135,195,178,111,66,82,149,194,162,94,63,96,
  165,195,148,80,64,111,178,191,131,70,69,127,189,185,116,62,74,139,194,176,104,60,86,154,198,165,92,58,96,164,193,149,
  80,64,116,178,188,130,66,66,126,187,189,130,71,73,126,178,175,117,66,79,139,186,171,110,67,93,156,189,158,92,62,104,
  168,186,143,80,67,121,180,182,128,69,70,134,190,179,116,60,75,147,193,169,104,60,91,164,195,155,87,57,103,175,190,140,
  77,64,122,188,184,123,66,69,138,194,173,107,60,79,153,196,161,95,59,93,169,197,151,87,65,110,181,192,133,74,68,126,
  190,182,117,67,79,145,197,173,103,63,87,155,197,160,92,63,99,168,196,149,83,67,112,177,190,131,72,73,131,189,182,115,
  64,83,148,195,170,99,61,97,167,199,157,84,60,110,178,194,140,71,65,127,190,188,123,61,73,144,194,174,105,57,88,163,
  199,163,92,57,102,175,194,147,79,61,118,185,187,130,68,68,135,194,179,116,64,78,151,197,168,102,61,91,166,195,151,86,
  60,108,182,194,138,75,63,122,191,188,124,68,71,138,197,177,110,63,82,154,200,164,95,62,97,169,197,147,81,65,114,183,
  191,128,68,69,129,194,187,117,64,78,143,197,174,101,59,87,157,199,163,90,61,102,172,198,148,79,65,117,180,187,128,67,
  75,140,195,182,111,58,81,151,193,164,92,54,95,167,195,153,81,59,113,183,194,139,71,64,126,186,183,124,66,77,149,197,
  173,106,60,89,165,198,159,91,58,102,177,195,145,80,62,119,189,186,125,70,77,148,202,172,98,55,86,164,203,157,86,60,
  104,180,199,140,74,64,120,190,193,125,66,72,137,198,182,109,63,85,153,199,167,95,64,101,168,196,149,79,63,114,181,194,
  136,71,70,129,189,187,121,65,80,146,195,175,104,59,90,159,195,161,89,60,108,178,195,144,74,62,124,188,189,129,66,71,
  140,194,180,113,57,75,148,194,170,105,59,90,164,195,157,90,59,106,178,190,139,76,64,124,189,183,122,65,71,140,195,173,
  108,62,83,158,199,162,93,57,94,170,196,145,79,60,110,183,190,129,69,66,129,194,182,112,61,76,145,197,168,96,57,86,
  159,197,154,84,60,104,174,194,138,72,64,119,185,188,124,66,75,139,193,174,101,54,81,151,194,162,89,56,98,169,197,150,
  77,58,111,178,190,134,67,63,124,184,183,122,64,76,143,189,167,100,55,89,162,195,157,87,55,102,174,192,143,75,60,119,
  185,184,123,62,65,136,193,176,110,58,78,155,200,168,99,58,92,168,194,146,80,57,108,183,193,135,71,63,124,192,184,119,
  66,74,144,198,174,105,61,84,156,199,161,92,62,98,170,195,142,77,65,118,186,192,128,68,72,134,195,185,113,62,79,147,
  200,175,103,62,91,159,199,161,88,61,102,172,199,151,82,68,118,180,190,131,69,74,135,190,181,114,62,85,154,197,170,98,
  57,95,167,199,159,86,59,109,179,195,142,73,63,127,190,187,124,63,73,145,197,175,108,59,86,160,197,161,92,57,98,173,
  196,149,82,61,115,186,190,132,70,67,134,197,182,115,63,78,151,198,165,95,56,88,165,199,153,84,58,102,177,196,141,76,
  62,117,189,192,127,67,69,131,194,179,110,66,86,155,200,164,90,60,97,169,198,149,79,63,110,179,195,136,69,65,122,187,
  188,121,65,77,142,196,178,105,58,84,153,196,164,90,58,100,169,195,149,77,60,114,179,191,135,69,68,132,190,183,117,59,
  75,147,196,174,104,57,89,162,197,160,87,55,104,178,194,142,74,60,123,191,188,125,62,65,137,195,176,108,55,74,151,199,
  170,103,59,91,168,200,155,86,56,103,179,193,136,73,63,123,193,186,120,65,73,144,201,175,103,59,84,159,203,161,88,58,
  98,175,201,144,73,59,113,187,195,129,67,71,135,198,185,110,60,80,150,200,170,93,55,90,164,203,160,85,59,105,177,200,
  146,74,65,124,189,192,126,62,72,140,196,180,108,57,86,159,197,164,90,57,102,176,198,149,75,56,115,184,189,129,63,64,
  136,198,186,119,60,77,153,197,167,97,55,94,174,201,154,83,57,110,186,195,138,71,61,125,193,186,121,62,69,143,201,176,
  106,58,81,158,200,161,91,58,97,174,196,142,75,60,114,187,191,127,67,68,133,197,184,112,58,75,145,199,170,97,57,88,
  164,202,160,87,59,101,172,195,142,74,64,120,185,189,125,63,70,137,193,179,108,56,81,153,200,173,97,53,88,161,197,160,
  87,57,105,174,193,143,71,58,121,186,187,126,60,68,142,196,179,112,56,81,158,198,168,94,52,96,174,198,154,82,53,112,
  186,197,142,69,59,130,194,183,121,59,71,151,202,175,104,52,81,165,202,160,89,51,98,179,200,150,80,57,116,193,195,131,
  65,62,133,198,182,112,59,78,157,206,169,93,55,95,176,205,150,76,58,113,190,200,133,62,61,129,199,190,114,54,69,143,
  202,179,101,55,89,166,206,162,82,54,107,181,203,144,69,56,125,
};
// ============================================================ VERSION 1.0: NEW PLACES (from Squirrel Hunter XP's photos)
// 8 Poors Island, 9 Downtown Square, 10 Midtown Towers, 11 Thompson Park overlook, 12 Thompson Park sled hill,
// 13 Watertown's Area 51, 14 Zoo New York. Place 4 is now Maggie's on the River, place 5 got the blue water tower.

int wrap300(int base, int scroll) { return (((base - scroll) % 300) + 300) % 300 - 40; }

// ---- the 10th Mountain Division patch: blue shield, red crossed bayonets, white border, MOUNTAIN tab
// subdued = the tan OCP version (dark bayonets and border). scale 1 = about 10x15 px.
void drawMtnPatch(int x, int y, int s, bool subdued) {
  uint16_t field = subdued ? rgb(170, 150, 110) : rgb(25, 55, 150);
  uint16_t edge  = subdued ? rgb(70, 60, 40) : TFT_WHITE;
  uint16_t blade = subdued ? rgb(60, 50, 35) : rgb(220, 40, 40);
  uint16_t tab   = subdued ? rgb(150, 130, 95) : rgb(25, 55, 150);
  int w = 10 * s, tabH = 3 * s, h = 12 * s;
  // tab on top
  cv.fillRect(x - 1, y - 1, w + 2, tabH + 2, edge);
  cv.fillRect(x, y, w, tabH, tab);
  if (s >= 3) textCX("MOUNTAIN", x + w / 2, y + (tabH - 7) / 2, 1, subdued ? rgb(60, 50, 35) : TFT_WHITE);
  else cv.drawFastHLine(x + s, y + tabH / 2, w - 2 * s, edge);
  // the shield (a rounded-bottom badge)
  int sy = y + tabH + s + 1;
  cv.fillRoundRect(x - 1, sy - 1, w + 2, h + 2, 3 * s, edge);
  cv.fillRoundRect(x, sy, w, h, 3 * s, field);
  // crossed bayonets
  for (int k = 0; k < s; k++) {
    cv.drawLine(x + 2 * s + k, sy + 2 * s, x + w - 2 * s + k - 1, sy + h - 2 * s, blade);
    cv.drawLine(x + w - 2 * s - k - 1, sy + 2 * s, x + 2 * s - k, sy + h - 2 * s, blade);
  }
  cv.fillRect(x + w / 2 - s, sy + h / 2 - s, 2 * s, 2 * s, blade);
}

// ---- little pieces
void drawPicnicTable(int x, int gy, uint16_t top) {
  cv.fillRect(x - 13, gy - 12, 26, 3, T(top));
  cv.fillRect(x - 15, gy - 7, 30, 2, T(top));
  uint16_t leg = T(rgb(225, 225, 220));
  cv.drawLine(x - 9, gy - 9, x - 12, gy, leg); cv.drawLine(x + 9, gy - 9, x + 12, gy, leg);
  cv.drawLine(x - 9, gy - 9, x - 6, gy, leg);  cv.drawLine(x + 9, gy - 9, x + 6, gy, leg);
}
void drawGrill(int x, int gy) {
  cv.drawFastVLine(x, gy - 10, 10, T(rgb(40, 40, 40)));
  cv.fillRoundRect(x - 5, gy - 16, 10, 6, 2, T(rgb(30, 30, 30)));
}
void drawPicnicShelter(int x, int gy) {          // Poors Island: brown metal roof, concrete half-walls, red-top tables
  uint16_t roof = T(rgb(110, 70, 45)), post = T(rgb(120, 85, 55)), wall = T(rgb(175, 172, 165));
  cv.fillTriangle(x - 40, gy - 34, x + 40, gy - 34, x, gy - 48, roof);
  cv.fillRect(x - 40, gy - 36, 80, 3, T(rgb(80, 50, 32)));
  for (int i = -36; i <= 36; i += 24) cv.fillRect(x + i - 1, gy - 34, 3, 34, post);
  cv.fillRect(x - 40, gy - 10, 14, 10, wall); cv.fillRect(x + 26, gy - 10, 14, 10, wall);
  drawPicnicTable(x - 6, gy, rgb(150, 60, 45));
  drawGrill(x + 50, gy);
}
void drawFlagpole(int x, int gy, uint32_t t) {
  cv.drawFastVLine(x, gy - 54, 54, T(rgb(200, 200, 205)));
  cv.fillCircle(x, gy - 55, 1, T(C_GOLD));
  int wv = (int)((t / 250) % 2);
  for (int r = 0; r < 7; r++) cv.drawFastHLine(x + 1, gy - 53 + r, 13 + (r % 2 ? wv : -wv), T(r % 2 ? TFT_WHITE : C_RED));
  cv.fillRect(x + 1, gy - 53, 6, 4, T(rgb(40, 60, 140)));
}
void drawMonument(int x, int gy) { cv.fillRect(x - 6, gy - 12, 12, 12, T(rgb(150, 150, 145))); cv.fillRect(x - 8, gy - 2, 16, 2, T(rgb(120, 120, 115))); }
void drawBannerLamp(int x, int gy) {             // black lamppost with a red banner (downtown)
  drawLamp(x, gy);
  cv.fillRect(x + 1, gy - 30, 5, 9, T(rgb(190, 40, 45)));
}
void drawWoodGazebo(int x, int gy) {             // Public Square: wooden octagon gazebo
  uint16_t wood = T(rgb(150, 105, 65)), dark = T(rgb(110, 75, 45)), roof = T(rgb(95, 85, 80));
  cv.fillTriangle(x - 26, gy - 30, x + 26, gy - 30, x, gy - 46, roof);
  cv.fillRect(x - 26, gy - 31, 52, 3, dark);
  cv.fillRect(x - 1, gy - 51, 2, 6, dark);
  for (int i = -22; i <= 22; i += 11) cv.fillRect(x + i - 1, gy - 28, 3, 24, wood);
  cv.fillRect(x - 26, gy - 4, 52, 4, dark);
  cv.drawFastHLine(x - 24, gy - 13, 48, wood);
  if (crowd == 3) for (int i = 0; i < 9; i++) cv.drawPixel(x - 24 + i * 6, gy - 29 + (i % 2), (i % 3 == 0) ? C_RED : (i % 3 == 1) ? TFT_GREEN : C_GOLD);
}
void drawStoneGazebo(int x, int gy) {            // Thompson Park overlook: stone pillars, red tile hip roof
  uint16_t stone = T(rgb(160, 150, 135)), roof = T(rgb(175, 70, 50)), roofD = T(rgb(140, 50, 40));
  cv.fillTriangle(x - 28, gy - 32, x + 28, gy - 32, x, gy - 50, roof);
  cv.drawLine(x - 28, gy - 32, x, gy - 50, roofD);
  cv.fillRect(x - 28, gy - 33, 56, 3, roofD);
  for (int i = -24; i <= 24; i += 16) { cv.fillRect(x + i - 2, gy - 30, 5, 30, stone); cv.drawFastHLine(x + i - 2, gy - 20, 5, T(rgb(130, 120, 105))); }
  cv.fillRect(x - 28, gy - 3, 56, 3, stone);
}
void drawStorefronts(int fb, int w, bool greys) { // old brick and painted storefronts along the square
  static const uint16_t tCOL[5] = {rgb(150, 70, 55), rgb(120, 140, 150), rgb(170, 90, 60), rgb(190, 170, 120), rgb(110, 80, 70)};
  int n = w / 30 + 1;
  for (int i = 0; i < n; i++) {
    int bx = i * 30, bh = 26 + (int)(hsh(91, i) % 14);
    bool depot = greys && i == 2;                  // only grey whiskers notice this one
    cv.fillRect(bx, fb - bh, 29, bh, T(depot ? rgb(130, 130, 135) : tCOL[i % 5]));
    for (int r = 0; r < 2; r++) for (int c = 0; c < 3; c++) cv.fillRect(bx + 3 + c * 9, fb - bh + 4 + r * 9, 5, 6, T(tint == 2 ? C_GLOW : rgb(60, 70, 80)));
    if (depot) { cv.fillRect(bx + 2, fb - 9, 25, 4, T(rgb(40, 150, 70))); }
  }
}
void drawClockTower(int x, int fb) {             // the tall stone church steeple
  uint16_t stone = T(rgb(150, 140, 125));
  cv.fillRect(x - 6, fb - 56, 12, 56, stone);
  cv.fillTriangle(x - 7, fb - 56, x + 7, fb - 56, x, fb - 78, T(rgb(110, 105, 100)));
  cv.fillCircle(x, fb - 46, 4, T(TFT_WHITE)); cv.drawFastVLine(x, fb - 49, 3, T(C_DARK)); cv.drawFastHLine(x, fb - 46, 3, T(C_DARK));
}
void drawMidtownTower(int x, int fb) {           // the tall tan apartment tower
  int bw = 30, bh = imin(84, fb - ST - 6);
  cv.fillRect(x - bw / 2, fb - bh, bw, bh, T(rgb(205, 185, 150)));
  cv.fillRect(x - bw / 2, fb - bh, bw, 3, T(rgb(170, 150, 120)));
  for (int y = fb - bh + 6; y < fb - 4; y += 6)
    for (int c = 0; c < 4; c++) cv.fillRect(x - bw / 2 + 3 + c * 7, y, 4, 3, T(tint == 2 && ((y + c) % 3) ? C_GLOW : rgb(90, 95, 110)));
}
void drawMill(int x, int fb) {                   // Maggie's on the River: the old red-brick mill
  cv.fillRect(x - 24, fb - 30, 48, 30, T(rgb(150, 60, 45)));
  cv.fillTriangle(x - 26, fb - 30, x + 26, fb - 30, x, fb - 38, T(rgb(90, 80, 75)));
  for (int r = 0; r < 3; r++) for (int c = 0; c < 5; c++) cv.fillRect(x - 21 + c * 9, fb - 26 + r * 8, 4, 5, T(tint == 2 ? C_GLOW : rgb(50, 45, 45)));
  cv.drawFastVLine(x + 22, fb - 28, 26, T(rgb(40, 40, 40)));                      // fire escape
  for (int y = fb - 26; y < fb; y += 8) cv.drawFastHLine(x + 18, y, 6, T(rgb(40, 40, 40)));
}
void drawMeshRailing(int gy, int w) {
  uint16_t c = T(rgb(70, 70, 75));
  cv.drawFastHLine(0, gy - 13, w, c);
  for (int x = 0; x < w; x += 3) cv.drawPixel(x + ((gy / 2) % 2), gy - 9, c);
  for (int x = 0; x < w; x += 3) cv.drawPixel(x + 1, gy - 5, c);
  for (int x = 6; x < w; x += 24) cv.drawFastVLine(x, gy - 13, 13, c);
}
void drawBlueTower(int x, int gy) {              // Thompson Park water tower: light blue, fluted column
  uint16_t blue = T(rgb(150, 200, 230)), blueD = T(rgb(115, 165, 200));
  cv.fillRect(x - 5, gy - 34, 11, 34, blue);
  for (int i = -3; i <= 3; i += 3) cv.drawFastVLine(x + i, gy - 34, 34, blueD);
  cv.fillEllipse(x, gy - 42, 13, 9, blue);
  cv.drawFastHLine(x - 12, gy - 42, 25, blueD);
  cv.fillTriangle(x - 7, gy - 49, x + 7, gy - 49, x, gy - 54, blueD);
  cv.drawFastVLine(x, gy - 60, 6, T(rgb(80, 80, 85)));
}
void drawHydrant(int x, int gy) { cv.fillRoundRect(x - 2, gy - 7, 5, 7, 1, T(C_ORANGE)); cv.fillRect(x - 3, gy - 5, 7, 2, T(C_ORANGE)); }
void drawPlayground(int x, int gy) {             // brown and green play set on wood chips
  uint16_t br = T(rgb(140, 95, 55)), gr = T(rgb(60, 140, 70));
  cv.fillRect(x - 16, gy - 20, 22, 3, br);
  cv.fillRect(x - 16, gy - 20, 3, 20, br); cv.fillRect(x + 3, gy - 20, 3, 20, br);
  cv.fillTriangle(x - 18, gy - 20, x + 8, gy - 20, x - 5, gy - 30, gr);
  cv.drawLine(x + 6, gy - 18, x + 20, gy - 2, gr); cv.drawLine(x + 6, gy - 17, x + 20, gy - 1, gr);   // slide
}
void drawSplashPad(int x, int gy, uint32_t t, bool on) {   // green arches and the big dump bucket (summer)
  uint16_t gr = T(rgb(70, 170, 90)), yl = T(rgb(200, 220, 60));
  for (int k = 0; k < 2; k++) {
    int ax = x - 18 + k * 16;
    cv.drawCircle(ax, gy, 8, gr); cv.drawCircle(ax, gy, 7, gr);
    cv.fillRect(ax - 9, gy, 19, 9, T(rgb(170, 170, 165)));
  }
  cv.fillRect(x - 28, gy - 1, 50, 2, T(rgb(160, 160, 155)));
  cv.drawFastVLine(x + 16, gy - 34, 34, gr); cv.drawFastVLine(x + 17, gy - 34, 34, gr);
  bool tip = on && ((t / 3000) % 3 == 0);
  if (tip) cv.fillTriangle(x + 12, gy - 38, x + 24, gy - 36, x + 20, gy - 30, yl);
  else cv.fillRoundRect(x + 11, gy - 40, 12, 8, 2, yl);
  if (!on) return;
  uint16_t wa = T(rgb(170, 215, 245));
  for (int i = 0; i < 8; i++) {
    int ph = (int)((t / 60 + i * 5) % 14);
    cv.drawPixel(x - 22 + i * 4 + (ph % 3), gy - 10 + ph, wa);
  }
  if (tip) for (int i = 0; i < 6; i++) cv.drawFastVLine(x + 10 + i * 3, gy - 30 + (int)((t / 40 + i * 3) % 8), 5, wa);
}
void drawArea51Sign(int x, int gy) {             // green pentagon sign with the alien head
  uint16_t post = T(rgb(190, 190, 195)), sign = T(rgb(35, 95, 55)), alien = T(rgb(130, 210, 90));
  cv.fillRect(x - 12, gy - 26, 2, 26, post); cv.fillRect(x + 11, gy - 26, 2, 26, post);
  cv.fillRect(x - 15, gy - 44, 31, 16, sign);
  cv.fillTriangle(x - 15, gy - 44, x + 16, gy - 44, x, gy - 52, sign);
  cv.fillEllipse(x, gy - 40, 5, 6, alien); cv.fillEllipse(x - 2, gy - 40, 1, 2, T(C_DARK)); cv.fillEllipse(x + 2, gy - 40, 1, 2, T(C_DARK));
  cv.fillRect(x - 13, gy - 31, 27, 2, T(rgb(220, 220, 200)));
  cv.fillRect(x - 13, gy - 26, 27, 5, T(rgb(35, 95, 55)));                       // the "VORTEX" plate
  cv.drawFastHLine(x - 10, gy - 24, 21, T(rgb(220, 220, 200)));
}
void drawPortalPipe(int x, int gy, uint32_t t, bool glow) {   // the old culvert in the brush ("the portal")
  cv.fillEllipse(x, gy - 6, 9, 7, T(rgb(120, 115, 105)));
  cv.fillEllipse(x, gy - 6, 6, 5, glow ? (((t / 120) % 2) ? rgb(120, 230, 140) : rgb(180, 120, 240)) : T(rgb(25, 25, 25)));
  for (int i = 0; i < 4; i++) cv.drawLine(x - 12 + i * 7, gy, x - 14 + i * 7, gy - 8, T(C_TREE2));
}
void drawZooGate(int x, int gy) {                // ZOO NEW YORK banner over the gate
  uint16_t post = T(rgb(110, 75, 45)), ban = T(rgb(30, 90, 60));
  cv.fillRect(x - 30, gy - 40, 4, 40, post); cv.fillRect(x + 27, gy - 40, 4, 40, post);
  cv.fillRect(x - 32, gy - 46, 64, 12, ban);
  if (x - 18 >= 0 && x + 18 <= SCW) textCX("ZOO NY", x, gy - 44, 1, T(C_CREAM));
}
void drawLogLodge(int x, int fb) {
  cv.fillRect(x - 26, fb - 18, 52, 18, T(rgb(140, 95, 55)));
  for (int y = fb - 16; y < fb; y += 4) cv.drawFastHLine(x - 26, y, 52, T(rgb(110, 72, 40)));
  cv.fillTriangle(x - 30, fb - 18, x + 30, fb - 18, x, fb - 32, T(rgb(80, 60, 45)));
  cv.drawFastVLine(x + 34, fb - 34, 34, T(rgb(200, 200, 205))); cv.fillRect(x + 35, fb - 34, 7, 4, T(C_RED));
}
void drawSpruce(int x, int base, int h) {
  uint16_t c = T(rgb(70, 110, 120));
  cv.fillTriangle(x, base - h, x - h / 3, base - h / 3, x + h / 3, base - h / 3, c);
  cv.fillTriangle(x, base - h * 2 / 3, x - h / 2, base, x + h / 2, base, c);
  if (snapSnow) drawSnowCap(x, base - h * 2 / 3, h / 4);
}
void drawSledHill(int fb, int w) {                // the big steep slope, woods on top, stairs with a railing
  uint16_t hill = T(snapSnow ? C_SNOW : rgb(95, 160, 75));
  cv.fillTriangle(-10, fb, w + 20, fb, w + 20, fb - 46, hill);
  cv.fillRect(w * 2 / 3, fb - 46, w, 46, hill);
  for (int i = 0; i < 5; i++) drawTree(snapSnow ? 5 : (i % 2 ? 1 : 0), w * 2 / 3 + i * 18, fb - 44, 22);
  for (int i = 0; i < 6; i++) cv.fillRect(w / 3 + i * 6, fb - 6 - i * 4, 6, 2, T(rgb(150, 145, 135)));
  cv.drawLine(w / 3, fb - 12, w / 3 + 36, fb - 34, T(rgb(70, 70, 75)));
}
void drawBarrel(int x, int gy) { cv.fillRoundRect(x - 4, gy - 11, 8, 11, 2, T(C_ORANGE)); cv.drawFastHLine(x - 4, gy - 8, 8, T(TFT_WHITE)); cv.drawFastHLine(x - 4, gy - 4, 8, T(TFT_WHITE)); }
void drawFlowerBed(int x, int gy) {
  cv.fillRect(x - 12, gy - 3, 24, 3, T(rgb(110, 75, 45)));
  if (snapSnow || season == 3) return;
  for (int i = 0; i < 6; i++) cv.fillCircle(x - 10 + i * 4, gy - 5, 1, T(i % 2 ? C_PINK : rgb(250, 220, 80)));
}
void drawSmokePuff(int x, int y, uint32_t t) {    // grown-up lore: a little puff drifting from the store
  int ph = (int)(t / 90 % 40);
  uint16_t c = mix565(skyColor(), rgb(220, 220, 220), 9);
  cv.fillCircle(x + ph / 2, y - ph, 2 + ph / 12, c);
  cv.fillCircle(x + ph / 2 + 4, y - ph - 3, 1 + ph / 14, c);
}
void drawOldSquirrels(int x, int gy, uint32_t t) { // grey whiskers sunning on a bench at Midtown
  drawBench(x, gy);
  setFur(1); drawSquirrel(1, x - 6, gy - 7, t, 0, 0, 0, 0);
  if ((hsh(sceneSeed, 5) & 1)) { setFur(2); drawSquirrel(1, x + 12, gy - 7, t, ((t / 1600) % 3 == 0) ? 1 : 0, 0, 0, 0); }
  setFur(fur);
}


// ---- the Black River Trail spots (photos, Dec 3)
void drawFieldRows(int fb, int w) {             // the Ambush Spot: the big cornfield
  bool corn = (lSeason == 1 || lSeason == 2) && !snapSnow;      // tall corn in summer and early fall
  uint16_t dirt = T(snapSnow ? C_SNOW : rgb(150, 125, 95));
  cv.fillRect(0, fb - 10, w, 12, dirt);
  if (corn) for (int x = 2; x < w; x += 5) { cv.drawFastVLine(x, fb - 22, 22, T(rgb(90, 150, 60))); cv.drawPixel(x + 1, fb - 18, T(rgb(220, 200, 90))); }
  else for (int r = 0; r < 3; r++) cv.drawFastHLine(0, fb - 8 + r * 3, w, T(snapSnow ? C_SNOWS : rgb(120, 95, 70)));
  // the island of trees in the middle of the field and the tree line behind
  for (int i = 0; i < 3; i++) drawTree(snapSnow ? 5 : 1, w / 2 - 14 + i * 14, fb - 6, 20);
}
void drawPylon(int x, int fb) {                 // power lines over the rest stop
  uint16_t c = T(rgb(120, 120, 125));
  cv.drawLine(x - 6, fb, x, fb - 46, c); cv.drawLine(x + 6, fb, x, fb - 46, c);
  cv.drawFastHLine(x - 10, fb - 38, 21, c); cv.drawFastHLine(x - 8, fb - 30, 17, c);
  for (int k = 0; k < 2; k++) cv.drawLine(0, fb - 52 + k * 8, x - 10, fb - 38 + k * 8, c);
  for (int k = 0; k < 2; k++) cv.drawLine(x + 10, fb - 38 + k * 8, SCW, fb - 30 + k * 8, c);
}
void drawWoodSign(int x, int gy, bool danger) {
  uint16_t post = T(rgb(90, 65, 45)), board = T(rgb(110, 80, 55));
  cv.fillRect(x - 12, gy - 22, 3, 22, post); cv.fillRect(x + 10, gy - 22, 3, 22, post);
  cv.fillRect(x - 13, gy - 24, 27, 13, board);
  for (int r = 0; r < 3; r++) cv.drawFastHLine(x - 10, gy - 21 + r * 3, 21, T(danger && r == 0 ? rgb(240, 210, 60) : rgb(220, 200, 120)));
}
void drawRailFence(int x, int gy, int len) {
  uint16_t c = T(rgb(110, 85, 60));
  cv.drawFastHLine(x, gy - 10, len, c); cv.drawFastHLine(x, gy - 5, len, c);
  for (int i = 0; i <= len; i += 16) cv.fillRect(x + i, gy - 13, 2, 13, c);
}
void drawRiverHouses(int fb, int w) {           // white houses across the river
  for (int i = 0; i < 3; i++) {
    int x = 16 + i * (w / 3);
    cv.fillRect(x, fb - 12, 22, 10, T(rgb(235, 235, 230)));
    cv.fillTriangle(x - 2, fb - 12, x + 24, fb - 12, x + 11, fb - 19, T(rgb(90, 95, 105)));
    cv.fillRect(x + 4, fb - 9, 4, 4, T(tint == 2 ? C_GLOW : rgb(80, 90, 110)));
  }
  drawSpruce(w - 22, fb - 2, 26);
}
void drawDarkPines(int fb, int w) {             // the tall dark pine forest across the river
  uint16_t c = T(rgb(30, 70, 45));
  for (int x = -6; x < w + 10; x += 9) {
    int h = 30 + (int)(hsh(x, 33) % 14);
    cv.fillTriangle(x, fb - h, x - 7, fb, x + 7, fb, c);
  }
}
// ---- landmarks behind and beside the trail for the new places (called from drawPlace)
void drawPlaceFar(int pl, int fb, int w, uint32_t t) {
  switch (pl) {
    case 4:  drawMill(w * 3 / 4, fb); break;
    case 5:  cv.fillEllipse(w / 2 + 10, fb + 10, w / 2 + 30, 34, T(snapSnow ? C_SNOWS : rgb(90, 160, 80)));
             drawBlueTower(w / 2 + 28, fb - 10); drawHydrant(w / 2 + 44, fb - 4); break;
    case 9:  drawStorefronts(fb, w, isElder()); drawClockTower(w - 26, fb); break;
    case 10: drawCity(fb, w); drawMidtownTower(w / 3, fb); break;
    case 11: { uint16_t hl = T(snapSnow ? C_SNOWS : C_HILL);
               cv.fillTriangle(-10, fb - 4, 60, fb - 22, 130, fb - 4, hl); cv.fillTriangle(90, fb - 4, 170, fb - 26, 260, fb - 4, hl);
               drawCity(fb + 4, w); break; }
    case 12: drawSledHill(fb, w); break;
    case 14: for (int i = 0; i < 4; i++) drawSpruce(14 + i * (w / 4), fb, 22 + (i % 2) * 6); drawLogLodge(w * 3 / 5, fb); break;
    case 15: { uint16_t hl = T(snapSnow ? C_SNOWS : C_HILL); cv.fillTriangle(-10, fb - 8, w / 3, fb - 30, w * 2 / 3, fb - 8, hl);
               cv.fillTriangle(w / 3, fb - 8, w * 3 / 4, fb - 26, w + 20, fb - 8, hl);
               for (int x = 0; x < w; x += 12) drawTree(snapSnow ? 5 : 2, x + 6, fb - 8, 18);      // the tree line all around
               drawFieldRows(fb, w); break; }
    case 16: drawRiverHouses(fb, w); break;
    case 17: for (int i = 0; i < 5; i++) drawSpruce(w / 2 + i * 22, fb, 26 + (i % 2) * 8); drawPylon(w / 3, fb); break;
    case 18: drawDarkPines(fb, w); break;
    case 19: case 20: drawRiverHouses(fb, w); break;      // houses on the far bank, seen through the trees
  }
}
// ---- the spot on the trail (his real hangout, photos 12/4) and Thompson Park extras
void drawOldTable(int x, int gy) {                           // weathered gray boards, metal pipe legs
  uint16_t top = T(rgb(150, 145, 135)), leg = T(rgb(90, 95, 100));
  cv.fillRect(x - 14, gy - 12, 28, 3, top); cv.drawFastHLine(x - 14, gy - 11, 28, T(rgb(120, 115, 108)));
  cv.fillRect(x - 16, gy - 7, 32, 2, top);
  cv.drawLine(x - 9, gy - 9, x - 12, gy, leg); cv.drawLine(x + 9, gy - 9, x + 12, gy, leg);
  cv.drawLine(x - 9, gy - 9, x - 6, gy, leg);  cv.drawLine(x + 9, gy - 9, x + 6, gy, leg);
}
void drawBoulder(int x, int gy) {                            // the big flat gray boulder
  cv.fillEllipse(x, gy - 5, 16, 7, T(rgb(130, 130, 128))); cv.fillEllipse(x - 2, gy - 8, 12, 3, T(rgb(160, 160, 156)));
}
void drawMultiTree(int x, int gy) {                          // the big old tree with several trunks
  uint16_t tr = T(C_TRUNK);
  for (int k = -1; k <= 1; k++) { cv.fillRect(x + k * 6 - 2, gy - 44 + abs(k) * 6, 5, 44 - abs(k) * 6, tr); cv.drawLine(x + k * 6, gy - 44, x + k * 14, gy - 56, tr); }
  if (snapSnow || lSeason == 3) { for (int k = -1; k <= 1; k++) drawSnowCap(x + k * 14, gy - 56, 4); return; }
  cv.fillCircle(x - 14, gy - 56, 12, T(leafColAt(C_TREE, x, 0))); cv.fillCircle(x + 14, gy - 58, 12, T(leafColAt(C_TREE, x, 1)));
  cv.fillCircle(x, gy - 64, 14, T(leafColAt(C_TREE2, x, 2)));
}
void drawCurvedShelter(int x, int gy) {                      // Thompson Park's long curved stone shelter
  uint16_t st = T(rgb(150, 145, 135)), dk = T(rgb(110, 105, 98)), roof = T(rgb(120, 60, 45));
  cv.fillRoundRect(x - 30, gy - 24, 60, 6, 3, roof);
  for (int i = 0; i < 5; i++) cv.fillRect(x - 27 + i * 13, gy - 18, 4, 18, st);
  cv.drawFastHLine(x - 30, gy - 1, 60, dk);
}
void drawMtnMonument(int x, int gy) {                        // the 10th Mountain Division monument
  cv.fillRect(x - 9, gy - 4, 18, 4, T(rgb(120, 120, 118)));
  cv.fillRect(x - 6, gy - 26, 12, 22, T(rgb(150, 150, 148)));
  drawMtnPatch(x - 4, gy - 22, 1, false);
}
void drawPlaceNear(int pl, int scroll, int w, uint32_t t) {
  int gy = G - 14;
  switch (pl) {
    case 4:  drawMeshRailing(gy, w); drawPicnicTable(wrap300(150, scroll), gy, rgb(120, 85, 55)); break;
    case 5: {
      drawStoneWall(wrap300(30 + (int)(sceneSeed % 30), scroll), G - 12, 70);
      drawLamp(wrap300(200, scroll), gy);
      int px = wrap300(130, scroll);
      bool summer = lSeason == 1 && !snapSnow;
      if (summer) drawSplashPad(px, gy, t, tint < 2 && weather != 1 && weather != 3);
      else drawPlayground(px, gy);
      break;
    }
    case 8:  drawPicnicShelter(wrap300(110 + (int)(sceneSeed % 40), scroll), gy);
             drawRock(wrap300(250, scroll), G - 13, 7); break;
    case 9:  drawWoodGazebo(wrap300(90, scroll), gy); drawFlagpole(wrap300(170, scroll), gy, t); drawMonument(wrap300(178, scroll), gy);
             drawBench(wrap300(220, scroll), gy); drawBannerLamp(wrap300(30, scroll), gy); drawHydrant(wrap300(250, scroll), gy);
             if (isElder() && !snapSnow && weather != 1 && weather != 3 && tint < 2) drawSmokePuff(75, G - 46, t);
             break;
    case 10: drawOldSquirrels(wrap300(80, scroll), gy, t); drawFlowerBed(wrap300(150, scroll), gy);
             drawLamp(wrap300(190, scroll), gy); drawFlagpole(wrap300(250, scroll), gy, t); break;
    case 11: drawStoneGazebo(wrap300(100, scroll), gy); drawCurvedShelter(wrap300(185, scroll), gy); drawMtnMonument(wrap300(262, scroll), gy); break;   // the pavilion, the curved stone shelter, the 10th Mountain monument
    case 12: drawBarrel(wrap300(70, scroll), gy); drawSign(wrap300(200, scroll), gy); break;
    case 13: { int sx = wrap300(100, scroll); drawArea51Sign(sx, gy); drawPortalPipe(wrap300(190, scroll), gy, t, vortexGlow(t)); break; }
    case 14: drawZooGate(wrap300(110, scroll), gy); drawBench(wrap300(220, scroll), gy); break;
    case 15: for (int i = 0; i < 6; i++) drawLeaf(wrap300(20 + i * 45, scroll), G - 13 + (i % 2), T(snapSnow ? C_SNOWS : (i % 2 ? C_MAPLE2 : rgb(170, 110, 60)))); break;
    case 16: { int px = wrap300(120, scroll);                 // the little dirt point at the water, a dry bush
               cv.fillTriangle(px - 30, gy + 2, px + 30, gy + 2, px, gy - 6, T(rgb(130, 105, 80)));
               for (int i = -3; i <= 3; i++) cv.drawLine(px + i * 2, gy - 4, px + i * 5, gy - 22 - (i & 1) * 4, T(rgb(120, 80, 50)));
               if (!snapSnow) drawGeese(wrap300(220, scroll / 2), G - 44 + 14); break; }
    case 17: drawRailFence(wrap300(10, scroll), gy, 110); drawPicnicTable(wrap300(150, scroll), gy, rgb(170, 170, 165));
             drawGrill(wrap300(178, scroll), gy); drawWoodSign(wrap300(70, scroll), gy, true); drawWoodSign(wrap300(240, scroll), gy, false);
             for (int i = 0; i < 4; i++) drawRock(wrap300(120 + i * 12, scroll), G - 12, 3); break;
    case 19: drawMultiTree(wrap300(60, scroll), gy); drawOldTable(wrap300(118, scroll), gy); drawBoulder(wrap300(160, scroll), gy);   // his spot: table, big tree, boulder
             for (int i = 0; i < 5; i++) { int rx = wrap300(222 + i * 6, scroll); cv.drawLine(rx, gy, rx + (i % 2 ? 2 : -2), gy - 20 - (i % 3) * 3, T(snapSnow ? C_SNOWS : rgb(215, 195, 150))); }   // tall reeds
             break;
    case 20: { int hx = wrap300(70, scroll);                  // under the big hemlock, looking down over the marsh to the river
               drawTree(5, hx, gy, 70); cv.fillRect(hx + 18, gy - 26, 6, 26, T(C_TRUNK));
               cv.fillTriangle(wrap300(130, scroll), gy, wrap300(200, scroll), gy, wrap300(165, scroll), gy - 4, T(rgb(120, 92, 62))); break; }   // the dirt path
    case 18: { int tx = wrap300(90, scroll);                  // the leaning tree over the water, rocks in the river
               cv.drawLine(tx, gy, tx + 26, gy - 40, T(C_TRUNK)); cv.drawLine(tx + 1, gy, tx + 27, gy - 40, T(C_TRUNK));
               for (int i = 0; i < 5; i++) cv.drawLine(tx + 26, gy - 40, tx + 14 + i * 7, gy - 52 + (i % 2) * 4, T(C_TRUNKD));
               for (int i = 0; i < 3; i++) drawRock(wrap300(170 + i * 22, scroll), G - 44 + 18 + i * 2, 4); break; }
  }
}

// ---- Trail Tip pictures: one for each kind of tip (cx = middle, gy = ground line of the picture box)
void drawTipPic(int lesson, int cx, int gy, int bx, int by, int bw, uint32_t now) {
  switch (lesson) {
    case 0: drawEbike(cx - 4, gy, 1); break;                                                         // Biking
    case 1: cv.fillTriangle(cx, gy - 44, cx - 20, gy - 24, cx + 20, gy - 24, rgb(240, 210, 40));      // Crossings: the yellow sign
            cv.fillTriangle(cx, gy - 4, cx - 20, gy - 24, cx + 20, gy - 24, rgb(240, 210, 40));
            cv.fillCircle(cx, gy - 34, 2, C_DARK); cv.drawLine(cx, gy - 31, cx, gy - 21, C_DARK);
            cv.drawLine(cx, gy - 21, cx - 4, gy - 14, C_DARK); cv.drawLine(cx, gy - 21, cx + 4, gy - 14, C_DARK);
            cv.drawLine(cx - 4, gy - 28, cx + 4, gy - 26, C_DARK); break;
    case 2: cv.fillRect(bx + 2, gy - 16, bw - 4, 18, C_RIVER);                                        // River
            for (int i = 0; i < 4; i++) cv.drawFastHLine(bx + 6 + ((i * 13 + (int)(now / 120)) % (bw - 16)), gy - 12 + (i % 2) * 6, 8, C_RIVERL); break;
    case 3: drawDeer(cx, gy - 20); break;                                                            // Wildlife
    case 4: for (int k = 0; k < 3; k++) { int lx = cx + (k - 1) * 10, ly = gy - 22 - (k == 1 ? 8 : 0);  // Plants: leaves of three
              cv.fillEllipse(lx, ly, 6, 9, rgb(60, 150, 60)); cv.drawLine(lx, ly + 8, cx, gy - 6, rgb(40, 100, 40)); } break;
    case 5: cv.fillEllipse(cx, gy - 22, 10, 7, rgb(240, 190, 40));                                    // Bugs: a bee
            for (int i = -4; i <= 4; i += 4) cv.drawFastVLine(cx + i, gy - 28, 12, C_DARK);
            cv.fillEllipse(cx - 4, gy - 32, 5, 4, TFT_WHITE); cv.fillEllipse(cx + 4, gy - 32, 5, 4, TFT_WHITE); break;
    case 6: drawCloud(cx - 12, gy - 40, rgb(130, 130, 145));                                          // Weather: storm cloud and lightning
            cv.fillTriangle(cx + 2, gy - 30, cx - 6, gy - 16, cx + 2, gy - 16, TFT_YELLOW);
            cv.fillTriangle(cx - 2, gy - 16, cx + 6, gy - 16, cx - 4, gy - 2, TFT_YELLOW); break;
    case 7: drawSnowman(cx, gy); break;                                                              // Winter
    case 8: cv.fillRoundRect(cx - 12, gy - 34, 24, 30, 4, C_ORANGE);                                  // Be seen: a bright vest
            cv.fillRect(cx - 12, gy - 24, 24, 3, rgb(230, 240, 120)); cv.fillRect(cx - 12, gy - 14, 24, 3, rgb(230, 240, 120));
            cv.fillTriangle(cx - 5, gy - 34, cx + 5, gy - 34, cx, gy - 26, C_SKY); break;
    case 9: setFur(0); drawSquirrel(1, cx - 12, gy, now, 0, 0, 0, 0);                                 // Buddies
            setFur(1); drawSquirrel(1, cx + 12, gy, now, 0, 0, 0, 0); setFur(fur); break;
    case 10: drawWalkerDog(cx, gy, (now / 300) % 2, 1); break;                                       // Dogs
    case 11: cv.fillRoundRect(cx - 9, gy - 26, 18, 26, 2, rgb(50, 120, 70));                         // Keep it clean: a trash can
             cv.fillRect(cx - 11, gy - 30, 22, 4, rgb(40, 95, 55)); cv.fillRect(cx - 3, gy - 33, 6, 3, rgb(40, 95, 55));
             for (int i = -5; i <= 5; i += 5) cv.drawFastVLine(cx + i, gy - 22, 18, rgb(35, 85, 50)); break;
    default: cv.fillEllipse(cx - 7, gy - 20, 8, 5, rgb(200, 120, 60)); cv.fillEllipse(cx + 7, gy - 20, 8, 5, rgb(150, 150, 155));   // Fair play: a paw shake
             drawHeart(cx, gy - 36, C_RED); break;
  }
}
// ============================================================ VERSION 1.0: WORLD RULES
// ---- the boot sound: the Apache warning, then the theme
void playApacheWarning() {
  if (!soundOn()) return;
  M5.Speaker.setChannelVolume(0, 255);
  M5.Speaker.playRaw(APACHE_WARN, sizeof(APACHE_WARN), 16000, false, 1, 0, true);
  musicHoldUntil = nowMs() + 1050;              // the theme waits until the warning is done
}

// ---- where the squirrel goes next (little ones stay close to home)
int pickPlace(int avoid) {
  if (stage <= 2) {
    static const int tNEAR[3] = {0, 2, 3};
    int c[3], n = 0;
    for (int i = 0; i < 3; i++) if (tNEAR[i] != avoid) c[n++] = tNEAR[i];
    return c[rnd(n)];
  }
  static const uint8_t tW[NPLACE] = {10, 10, 10, 10, 9, 9, 9, 8, 8, 6, 4, 5, 5, 3, 4, 7, 6, 6, 7, 8, 6};
  int wt[NPLACE], tot = 0;
  for (int i = 0; i < NPLACE; i++) {
    int w = tW[i];
    if (i == 10 && isElder()) w = 14;                         // grey whiskers hang out at Midtown Towers
    if (i == 12 && lSeason == 3) w = 9;                       // sledding season
    if (i == 14 && lTint == 2) w = 1;                         // the zoo is closed at night
    if (i == pet.pawHint && stage >= 3) w += 6;               // following in an ancestor's pawprints
    if (i == avoid) w = 0;
    wt[i] = w; tot += w;
  }
  int r = (int)rnd(imax(1, tot));
  for (int i = 0; i < NPLACE; i++) { if (r < wt[i]) return i; r -= wt[i]; }
  return 1;
}

// explore trips per place (places 16 and up live in the second little table)
int placeVisitN(int pl) { return (pl >= 0 && pl < 16) ? pet.placeVisits[pl] : (pl >= 16 && pl < 24) ? pet.placeVisits2[pl - 16] : 0; }
void notePlaceVisit(int pl) {
  if (pl >= 0 && pl < 16) { if (pet.placeVisits[pl] < 250) pet.placeVisits[pl]++; }
  else if (pl >= 16 && pl < 24) { if (pet.placeVisits2[pl - 16] < 250) pet.placeVisits2[pl - 16]++; }
}

// ---- "home when the lamp comes on" (the latchkey rule)
bool lampHome() { return !snowedIn && stage >= 1 && stage <= 2 && lTint == 2; }
bool inDen() { return stage >= 1 && (snowedIn || lampHome()); }
void familyStory();
void lampTick() {
  bool home = lampHome();
  if (home && !pet.lampHome) {
    pet.lampHome = 1;
    toast("The lamp is on! $ heads home.");
    pendEx[EX_LAMP] = true;
    int d = worldDay() % 250 + 1;                            // a family story by the lamp, now and then
    if (pet.famStoryDay != d && (int)(dr(40, worldDay()) % 100) < 30) { pet.famStoryDay = d; familyStory(); }
    saveGame();
  } else if (!home && pet.lampHome) {
    pet.lampHome = 0;
    if (lTint == 0 && stage >= 1 && !dead) {
      if (explained(EX_LAMP)) toast("Lamp's out! Out the door, $!");      // after the first morning, just a note
      else queueCard("Good morning!", "The lamp is out. Out the door! Go have fun.", "", 0, 1);
    }
    saveGame();
  }
}

// ---- nest finds per day survive a restart (no reboot trick)
void noteNestFind() { pet.nestDay = (int16_t)worldDay(); pet.nestFinds = (uint8_t)nestFindToday; }
void restoreNestFinds() { nestFindToday = (pet.nestDay == (int16_t)worldDay()) ? pet.nestFinds : 0; }

// ---- destiny remembers: a brand-new family can't be rerolled forever
// Every new family on this device takes a ticket (kept in its own place that Erase Everything doesn't touch).
// The first three starts are different; from the third on, the same device always gets the third one.
uint32_t lockSeed(uint32_t kind, int n) {
#ifdef SG_TEST
  uint64_t mac = 0xA1B2C3D4E5F6ULL;
#else
  uint64_t mac = ESP.getEfuseMac();
#endif
  return hsh((uint32_t)mac ^ (uint32_t)(mac >> 32) ^ (kind * 0x27D4EB2Du), (uint32_t)n * 7919u + 13u) | 1u;
}
int takeNewGameTicket() {
  prefs.begin("sqgL", false);
  int n = prefs.getInt("n", 0);
  if (n < 1000) prefs.putInt("n", n + 1);
  prefs.end();
  return imin(n, 2);
}

// ---- family stories: told by the lamp, built from the family tree's real saved numbers
void familyStory() {
  char b[200];
  if (fam.treeN == 0) {
    static const char* const tN[5] = {
      "Nutty once buried 100 acorns along the Black River Trail... and forgot 99 of them!",
      "Nutty stood up tall every time an Apache flew over. It was his favorite!",
      "Nutty fell asleep in a hollow log and woke up all the way at Thompson Park!",
      "They say Nutty could hear an acorn drop from across the Black River.",
      "Nutty's secret: always bury one acorn where you'll trip over it."};
    snprintf(b, sizeof(b), "By the lamp, $ heard a story about Nutty, the legend. %s", tN[dr(41, worldDay()) % 5]);
    pet.pawHint = 255;
  } else {
    const TreeEntry& e = fam.tree[dr(41, worldDay()) % fam.treeN];
    int back = fam.generation - e.gen;
    const char* rel = back <= 1 ? (e.girl ? "Mom" : "Dad") : back == 2 ? (e.girl ? "Grandma" : "Grandpa") : (e.girl ? "Great-grandma" : "Great-grandpa");
    int opts[4], n = 0;
    if (e.favPlace < NPLACE) opts[n++] = 0;
    if (e.favGame < NG && e.favBest > 0) opts[n++] = 1;
    if (e.hl < NJ) opts[n++] = 2;
    opts[n++] = 3;
    int k = opts[dr(42, worldDay()) % n];
    if (k == 0) { snprintf(b, sizeof(b), "By the lamp, $ heard about %s %s, who loved %s more than anywhere.", rel, NAMES[e.name], PLACE_NAMES[e.favPlace]); pet.pawHint = e.favPlace; }
    else if (k == 1) snprintf(b, sizeof(b), "By the lamp, $ heard that %s %s was the best at %s %s. Best score: %d!", rel, NAMES[e.name], GAMES[e.favGame].line1, GAMES[e.favGame].line2, e.favBest);
    else if (k == 2) snprintf(b, sizeof(b), "By the lamp, $ heard that %s %s once saw: %s!", rel, NAMES[e.name], JOURNAL[e.hl].name);
    else snprintf(b, sizeof(b), "By the lamp, $ heard about %s %s, who lived %d trail days on the Black River Trail.", rel, NAMES[e.name], e.age);
  }
  queueCard("Family story", b, "", 0, 0);
  jAdd(J_FAMSTORY);
}

// ---- Watertown's Area 51: the Thompson Park Vortex
bool vortexGlow(uint32_t t) { return place == 13 && ((t / 3000) % 6 == 0); }
void checkVortex(int where) {
  int d = worldDay() % 250 + 1;
  if (pet.vortexToday == d) return;
  int pct = where == 13 ? 18 : (where == 5 || where == 11 || where == 12) ? 2 : 0;
  if (pct == 0 || (int)(dr(43, pet.findIdx * 5 + worldDay()) % 100) >= pct) return;
  pet.vortexToday = d;
  int to = pickPlace(where);
  place = to; fam.place = to; sceneSeed = esp_random(); fam.sceneSeed = sceneSeed;
  char b[200];
  bool longAgo = (dr(44, worldDay()) % 10) == 0;          // ultra rare
  if (longAgo) {
    snprintf(b, sizeof(b), "$ crawled into the old pipe by the Area 51 sign... everything went swirly... $ saw Thompson Park long ago, in 1916! $ popped out at %s holding an old penny!", PLACE_NAMES[to]);
    int got = addNuts(3, true);
    char r[30];
    if (got > 0) snprintf(r, sizeof(r), "+%d nuts", got); else snprintf(r, sizeof(r), "A strange old penny");
    jAdd(J_TIMETRAVEL);
    queueCard("Came back from long ago!", b, r, 7, 3);
  } else {
    snprintf(b, sizeof(b), "$ crawled into the old pipe by the Area 51 sign... everything went swirly... and $ popped out at %s! Where am I?!", PLACE_NAMES[to]);
    queueCard("The Vortex!", b, "", 0, 1);
  }
  jAdd(J_VORTEX);
  pendEx[EX_AREA51] = true;
}
void drawUFO(int x, int y, uint32_t t) {
  cv.fillEllipse(x, y - 4, 6, 4, rgb(150, 230, 240));
  cv.fillEllipse(x, y, 15, 4, rgb(170, 170, 180));
  for (int i = 0; i < 4; i++) cv.fillCircle(x - 10 + i * 7, y + 1, 1, ((t / 150 + i) % 2) ? rgb(120, 255, 120) : C_GOLD);
  if ((t / 400) % 3 == 0) for (int k = 0; k < 6; k++) cv.drawLine(x - 3 + k, y + 4, x - 8 + k * 3, y + 22, rgb(170, 255, 190));
}
// ============================================================ VERSION 1.0: SQUIRREL HUNTER XP'S GAMES
// jump/duck keys shared by the side-scrollers (like Black River Dash)
void sideKeys(bool* jp, bool* jh, bool* dp, bool* dh) {
  if (IS_CARDPUTER) {
    *jp = evAp || evUp || evKey == 'w';
    *jh = keyHeld(' ') || keyHeld(';') || keyHeld('w');
    *dp = evDown || evKey == 's';
    *dh = keyHeld('.') || keyHeld('s');
  } else { *jp = evAp; *jh = M5.BtnA.isPressed(); *dp = evBp; *dh = M5.BtnB.isPressed(); }
}
int shxpOutfitNow() { return snowGround ? 2 : (lSeason == 1 ? 0 : 1); }
void drawSayBox(const char* s, int y) {               // a little speech panel
  int w = SCR_W - 16, cpl = imax(8, (w - 8) / 6), lines = ((int)strlen(s) + cpl - 1) / cpl + 1;
  int h = imin(lines * 10 + 6, SCR_H - y - 14);
  cv.fillRoundRect(8, y, w, h, 5, C_MENU);
  cv.drawRoundRect(8, y, w, h, 5, C_WOOD);
  drawWrap(s, SCR_W / 2, y + 4, 1, C_CREAM, w - 8);
}

// ============================================================ 22 TRAIL RIDE
// Squirrel Hunter XP hops off the e-bike and lets your squirrel ride it, Chestnut in the front basket.
// California Games style: jump cracks, roots and potholes, duck branches, slow down for people,
// hold A in the air off a ramp for spins, and the Insta360 snaps wildlife on the way. 3 tumbles and it's over.
#define TR_OBJ 8
float trDist = 0, trSpeed = 0, trY = 0, trVy = 0, trSpin = 0, trNextSpawn = 0, trCourse = 3000;
int trCrashes = 0, trStyle = 0, trAcorns = 0, trPhotos = 0, trTricks = 0, trPassed = 0;
uint32_t trCrashT = 0, trMsgT = 0, trFinishT = 0, trRideMs = 0;
const char* trMsg = "";
bool trAir = false, trDuck = false, trMade = false, trRampAir = false;   // spins only off a ramp
float toX[TR_OBJ]; int8_t toK[TR_OBJ]; uint8_t toDone[TR_OBJ], toH[TR_OBJ];
// kinds: 0 crack 1 root 2 pothole (jump)  3 low branch (duck)  4 walker 5 dog walker 6 geese (slow down)
//        7 ramp  8 acorn  9 deer 10 heron (photo)
const uint32_t TR_INTRO = 2600;
int trGround() { return SCR_H - 16; }
int trBikeX() { return isWideScreen() ? 70 : 42; }
float trScale() { return SCR_W / 240.0f; }
void trSay(const char* m, uint32_t now) { trMsg = m; trMsgT = now; }
void trSpawn(float at) {
  for (int i = 0; i < TR_OBJ; i++) if (toK[i] < 0) {
    int r = (int)rnd(100);
    int k = r < 13 ? 0 : r < 25 ? 1 : r < 34 ? 2 : r < 46 ? 3 : r < 56 ? 4 : r < 62 ? 5 : r < 68 ? 6 : r < 78 ? 7 : r < 92 ? 8 : (rnd(2) ? 9 : 10);
    if (gStep() <= 1 && k == 2) k = 0;
    if (snapSnow && (k == 6 || k == 10)) k = 8;            // no geese or herons in the snow
    toK[i] = k; toX[i] = at; toDone[i] = 0; toH[i] = (k == 8 && rnd(3) == 0) ? 26 : 0;
    return;
  }
}
void trailInit() {
  for (int i = 0; i < TR_OBJ; i++) toK[i] = -1;
  trDist = 0; trSpeed = 0; trY = 0; trVy = 0; trSpin = 0; trAir = false; trDuck = false; trMade = false; trRampAir = false;
  trCrashes = 0; trStyle = 0; trAcorns = 0; trPhotos = 0; trTricks = 0; trPassed = 0;
  trCrashT = 0; trMsgT = 0; trFinishT = 0; trRideMs = 0; trMsg = "";
  trCourse = 11.0f * SCR_W;
  trNextSpawn = SCR_W * 1.1f;
}
int trailScore() {
  int sc = trStyle + trAcorns * 3 + trPhotos * 4 + trPassed * 2;
  if (trMade) sc += 20 + imax(0, 45 - (int)(trRideMs / 1000));
  return sc;
}
void trailFinish() {
  int sc = trailScore();
  char b[150];
  if (trMade) snprintf(b, sizeof(b), "Made it to the finish in %d seconds! Squirrel Hunter XP got his bike back. Spins %d, acorns %d, photos %d.",
                       (int)(trRideMs / 1000), trTricks, trAcorns, trPhotos);
  else snprintf(b, sizeof(b), "Three tumbles, but Chestnut is OK! Spins %d, acorns %d, photos %d.", trTricks, trAcorns, trPhotos);
  gameEnd(trMade ? winTitle() : "Tumble! Good ride!", b, sc, sc / 7, 8 + imin(sc / 4, 14));
}
void trCrash(const char* m, uint32_t now) {
  trCrashes++; trCrashT = now; trSay(m, now); PLAY(J_NO);
  trAir = false; trY = 0; trVy = 0; trSpin = 0;
  if (trCrashes >= 3) { trFinishT = now; trMade = false; }
}
void trailUpdate(uint32_t now) {
  float dt = gDt(now);
  if (dt > 0.033f) dt = 0.033f;
  if (since(now, gT0) < TR_INTRO) return;
  if (trFinishT) { if (since(now, trFinishT) > 1800) trailFinish(); return; }
  trRideMs += (uint32_t)(dt * 1000);
  bool jp, jh, dp, dh; sideKeys(&jp, &jh, &dp, &dh);
  float k = trScale();
  bool crashed = trCrashT && since(now, trCrashT) < 1300;
  float cruise = (72 + gStep() * 9) * k, slow = 34 * k;
  trDuck = dh && !trAir && !crashed;
  float target = crashed ? 0 : (dh ? slow : cruise);
  trSpeed += (target - trSpeed) * clampf(dt * (dh ? 3.5f : 1.3f), 0, 1);
  if (jp && !trAir && !crashed) { trAir = true; trRampAir = false; trVy = -150; trSpin = 0; beep(700, 30); }
  if (trAir) {
    trVy += 430 * dt; trY += trVy * dt;
    if (jh && trRampAir && trY < -12) trSpin += dt * (520 + gStep() * 40);   // off a ramp, hold A: spin!
    if (trY >= 0) {
      trY = 0; trAir = false;
      int spins = (int)(trSpin / 360.0f);
      float rem = fmodf(trSpin, 360.0f);
      if (rem > 100 && rem < 260) trCrash("Wobbly landing!", now);
      else if (spins > 0 || rem >= 260) {
        int s = spins + (rem >= 260 ? 1 : 0);
        trTricks += s; trStyle += s * 8; PLAY(J_REWARD);
        trSay(s >= 2 ? "Double spin! Rad!" : "Spin! Nice landing!", now);
      }
      trSpin = 0;
    }
  }
  trDist += trSpeed * dt;
  int bx = trBikeX();
  for (int i = 0; i < TR_OBJ; i++) if (toK[i] >= 0) {
    if (toK[i] >= 4 && toK[i] <= 6) toX[i] += 16 * k * dt;              // people and geese move along too
    float sx = toX[i] - trDist + bx;
    if (!toDone[i] && sx < bx + 10) {
      toDone[i] = 1;
      int kk = toK[i];
      bool fresh = !(trCrashT && since(now, trCrashT) < 1300);
      if (kk <= 2) { if (fresh) { if (trY > -6) trCrash(kk == 0 ? "Bonk! A crack!" : kk == 1 ? "Bonk! A root!" : "Bonk! A pothole!", now); else trStyle += 1; } }
      else if (kk == 3) { if (fresh) { if (!trDuck) trCrash("Duck! A low branch!", now); else trStyle += 1; } }
      else if (kk <= 6) {
        if (fresh && trSpeed > slow * 1.35f) trCrash(kk == 6 ? "Geese got upset!" : "Slow down for people!", now);
        else if (fresh) { trPassed++; trSay(kk == 6 ? "Easy past the geese..." : "On your left! Thanks!", now); beep(2600, 60); }
      }
      else if (kk == 7) { if (!trAir && fresh) { trAir = true; trRampAir = true; trVy = -205; trSpin = 0; trSay("Ramp! Hold to spin!", now); beep(900, 40); } }
      else if (kk == 8) { if (fabsf(-trY - toH[i]) < 16) { trAcorns++; PLAY(J_PICK); toK[i] = -1; continue; } }
      else if (kk >= 9) { if (!trAir && fresh) { trPhotos++; trSay(kk == 9 ? "Snap! A deer!" : "Snap! A heron!", now); beep(1800, 40); } }
    }
    if (sx < -50) toK[i] = -1;
  }
  float gap = (150 - gStep() * 14) * k;
  while (trNextSpawn < trDist + SCR_W + 40 && trNextSpawn < trCourse - SCR_W * 0.5f) { trSpawn(trNextSpawn); trNextSpawn += gap * (0.75f + rnd(60) / 100.0f); }
  if (trDist >= trCourse) { trFinishT = now; trMade = true; PLAY(J_WIN); trSay("Finish!", now); }
}
void drawGeese(int x, int g) {
  for (int i = 0; i < 3; i++) {
    int gx = x + i * 9, gy = g - (i % 2);
    cv.fillEllipse(gx, gy - 4, 4, 3, rgb(140, 120, 95));
    cv.drawLine(gx + 3, gy - 6, gx + 4, gy - 11, C_DARK); cv.fillRect(gx + 4, gy - 12, 3, 2, C_DARK);
  }
}
void drawCheckered(int x, int g) {
  cv.drawFastVLine(x, g - 44, 44, C_DARK);
  for (int r = 0; r < 3; r++) for (int c = 0; c < 4; c++) cv.fillRect(x + 1 + c * 4, g - 44 + r * 4, 4, 4, ((r + c) % 2) ? TFT_WHITE : C_DARK);
}
void trailDraw(uint32_t now) {
  useSnapshot();
  int g = trGround();
  setScene(14, g, SCR_H);
  drawPlace(1, trDist, now);
  uint32_t el = since(now, gT0);
  int bx = trBikeX();
  float fx = trCourse - trDist + bx + 30;                        // the finish line, Squirrel Hunter XP waiting
  if (fx < SCR_W + 50) { drawCheckered((int)fx, g); shxpWalk((int)fx + 26, g, 0, 0, shxpOutfitNow()); }
  for (int i = 0; i < TR_OBJ; i++) if (toK[i] >= 0) {
    int x = (int)(toX[i] - trDist) + bx;
    if (x < -50 || x > SCR_W + 50) continue;
    switch (toK[i]) {
      case 0: cv.drawLine(x - 7, g - 1, x - 2, g + 2, C_DARK); cv.drawLine(x - 2, g + 2, x + 3, g - 1, C_DARK); cv.drawLine(x + 3, g - 1, x + 8, g + 2, C_DARK); break;
      case 1: cv.fillEllipse(x, g - 1, 9, 3, C_TRUNKD); cv.drawLine(x - 9, g, x - 14, g + 3, C_TRUNKD); break;
      case 2: cv.fillEllipse(x, g + 1, 10, 3, rgb(70, 70, 75)); cv.drawEllipse(x, g + 1, 11, 4, rgb(120, 120, 125)); break;
      case 3: { int by = g - 40; cv.drawLine(x - 30, 14, x, by, C_TRUNK); cv.drawLine(x - 30, 15, x, by + 1, C_TRUNK);
                for (int l = 0; l < 4; l++) drawLeaf(x - 4 - l * 7, by - 3 + l * 2, snapSnow ? C_SNOW : C_LEAF1); break; }
      case 4: drawJogger(x, g, (now / 220) % 2, rgb(90, 150, 210)); break;
      case 5: drawWalkerDog(x, g, (now / 220) % 2, 1); break;
      case 6: drawGeese(x - 9, g); break;
      case 7: cv.fillTriangle(x - 14, g, x + 14, g, x + 14, g - 11, rgb(150, 105, 60)); cv.drawLine(x - 14, g, x + 14, g - 11, rgb(110, 75, 40)); break;
      case 8: drawBigAcorn(x, g - 10 - toH[i], C_NUT); break;
      case 9: drawDeer(x, g - 20); break;
      case 10: drawHeron(x, g - 12); break;
    }
  }
  bool crashed = trCrashT && since(now, trCrashT) < 1300;
  int by = g + (int)trY;
  float rem = fmodf(trSpin, 360.0f);
  int dir = (rem > 90 && rem < 270) ? -1 : 1;                   // spinning: the bike flips around
  if (el < TR_INTRO) shxpWalk(bx + 44, g, (now / 300) % 2, 0, shxpOutfitNow());
  drawEbike(bx, by, dir);
  setFur(fur);
  drawSquirrel(1, bx - 3, by - (trDuck ? 12 : 18), now, crashed ? 1 : (trDuck ? 0 : 3), crashed ? 2 : 0, 0, 1);
  if (!crashed) drawChestnut(MX(bx, 19, dir), by - 27);
  else {                                                        // Chestnut pops out of the basket, then hops back in
    float cp = clampf(since(now, trCrashT) / 1300.0f, 0, 1);
    drawChestnut(bx + 19 + (int)(cp * 14), by - 27 - (int)(sinf(cp * 3.14f) * 26));
    drawSkiggles(bx - 30, by - 34, now);
  }
  if (trAir && trSpin > 0) for (int i = 0; i < 3; i++) cv.drawCircle(bx, by - 20, 26 + i * 3, rgb(255, 255, 255));
  // HUD
  cv.fillRect(0, 0, SCR_W, 12, C_MENU);
  char b[40]; snprintf(b, sizeof(b), "%ds  Acorns %d", (int)(trRideMs / 1000), trAcorns);
  textAt(b, 3, 2, 1, C_CREAM);
  drawLives(3 - trCrashes, 3);
  int pw = SCR_W - 6; cv.drawFastHLine(3, 13, pw, C_DIM);
  cv.fillCircle(3 + (int)(pw * clampf(trDist / trCourse, 0, 1)), 13, 2, C_GOLD);
  if (el < TR_INTRO) drawSayBox("Squirrel Hunter XP: Take her for a spin! Chestnut's riding shotgun.", 20);
  else if (trMsgT && since(now, trMsgT) < 1000) textC(trMsg, 22, 1, TFT_YELLOW);
  gameHelp(isWideScreen() ? DEV("Space: jump (hold: spin)  \x19 duck", "FRONT: jump (hold: spin) SIDE: duck") : DEV("Spc jump  \x19 duck", "FRONT jump SIDE duck"));
}

// ============================================================ 23 STAB-BRAKE HILL
// An acorn soapbox kart down the Thompson Park hill, on the sidewalk (the road is too fast).
// Let gravity pull you to about 15, squeeze the brakes down to 8-10, let go, repeat: stab braking.
// Riding the brakes heats them up until they fade. Slow to 10 and ring the bell for people.
// Too fast for too long = a safe "whoa" ending (leaf pile, hedge or a jogger), and the run's nuts are lost.
#define KT_OBJ 5
float ktV = 0, ktPos = 0, ktHeat = 0, ktOver = 0, ktMax = 0, ktGreen = 0, ktTime = 0, ktNext = 0, ktLen = 700;
bool ktFade = false, ktMade = false;
int ktSafe = 0, ktClose = 0, ktFades = 0, ktBells = 0;   // ktRescue lives in the state section
uint32_t ktEndT = 0, ktBellT = 0, ktMsgT = 0, ktBumpT = 0;
const char* ktMsg = "";
float koX[KT_OBJ]; int8_t koK[KT_OBJ]; uint8_t koDone[KT_OBJ], koRang[KT_OBJ];
// kinds: 0 walker 1 jogger 2 dog walker 3 crack
const uint32_t KT_INTRO = 3200;
int ktGround() { return SCR_H - 20; }
int ktX() { return isWideScreen() ? 84 : 46; }
float ktPxFt() { return SCR_W / 110.0f; }
void ktSay(const char* m, uint32_t now) { ktMsg = m; ktMsgT = now; }
void kartInit() {
  for (int i = 0; i < KT_OBJ; i++) koK[i] = -1;
  ktV = 3; ktPos = 0; ktHeat = 0; ktOver = 0; ktMax = 0; ktGreen = 0; ktTime = 0; ktNext = 60;
  ktFade = false; ktMade = false; ktSafe = 0; ktClose = 0; ktFades = 0; ktRescue = -1; ktBells = 0;
  ktEndT = 0; ktBellT = 0; ktMsgT = 0; ktBumpT = 0; ktMsg = "";
  ktLen = 560 + gStep() * 30;
}
int kartScore() {
  int sc = (int)(ktGreen * 3) + ktSafe * 5 - ktClose * 4 - ktFades * 5 + (ktMax <= 20.5f ? 15 : 0);
  return imax(0, sc);
}
void kartFinish() {
  char b[220];
  if (ktRescue >= 0) {
    const char* how = ktRescue == 0 ? (lSeason == 2 ? "rolled into a giant pile of leaves" : "rolled into a big soft hedge")
                                    : "got caught by a friendly jogger";
    snprintf(b, sizeof(b), "Too fast! The kart %s. \"Whooopsies! You OK, little guy?\" Never chase a runaway on a bike: you'd have to go even faster. Stab the brakes and stay in control!", how);
    gameEnd(W_OOPS(), b, 0, 0, 3);                            // safe, but the run's nuts are lost
    queueTip(0);
    return;
  }
  int sc = kartScore();
  int pct = ktTime > 0 ? (int)(ktGreen * 100 / ktTime) : 0;
  snprintf(b, sizeof(b), "Bottom of the hill! Green zone %d%% of the ride, top speed %d mph, passed %d people safely.%s",
           pct, (int)(ktMax + 0.5f), ktSafe, ktFades ? " Brakes overheated: stab them, don't ride them!" : "");
  gameEnd(sc >= 70 ? winTitle() : "Nice and steady!", b, sc, sc / 8, 6 + imin(sc / 5, 14));
}
void ktSpawn(float at) {
  for (int i = 0; i < KT_OBJ; i++) if (koK[i] < 0) {
    int r = (int)rnd(100);
    koK[i] = r < 30 ? 0 : r < 50 ? 1 : r < 70 ? 2 : 3;
    koX[i] = at; koDone[i] = 0; koRang[i] = 0;
    return;
  }
}
void kartUpdate(uint32_t now) {
  float dt = gDt(now);
  if (dt > 0.05f) dt = 0.05f;
  if (since(now, gT0) < KT_INTRO) return;
  if (ktEndT) {
    if (ktRescue >= 0) ktV = fmaxf(0, ktV - 30 * dt);
    if (since(now, ktEndT) > 2400) kartFinish();
    return;
  }
  bool brake = IS_CARDPUTER ? (keyHeld(' ') || keyHeld('.') || keyHeld('s')) : M5.BtnA.isPressed();
  bool bell = IS_CARDPUTER ? (evKey == 'b' || evRight) : evBp;
  if (bell) { ktBellT = now; ktBells++; PLAY(J_BELL);
              for (int i = 0; i < KT_OBJ; i++) if (koK[i] >= 0 && koK[i] <= 2 && koX[i] - ktPos > 0 && koX[i] - ktPos < 60) koRang[i] = 1; }
  float hill = clampf(ktPos / ktLen, 0, 1);
  float grade = 1.5f + 0.9f * sinf(hill * 3.1416f) + gStep() * 0.15f;     // steepest in the middle
  if (brake) {
    ktHeat += 34 * dt;
    ktV -= (ktFade ? 1.8f : 8.0f) * dt;
  } else ktHeat -= 20 * dt;
  ktHeat = clampf(ktHeat, 0, 100);
  if (!ktFade && ktHeat >= 100) { ktFade = true; ktFades++; ktSay("Brake fade! Cool off!", now); PLAY(J_NO); }
  if (ktFade && ktHeat < 35) { ktFade = false; ktSay("Brakes cooled off.", now); }
  ktV = clampf(ktV + grade * dt, 0, 35);
  if (ktV > ktMax) ktMax = ktV;
  ktTime += dt;
  if (ktV >= 8 && ktV <= 15) ktGreen += dt;
  if (ktV > 20) ktOver += dt; else ktOver = fmaxf(0, ktOver - dt * 0.6f);
  if (ktOver > 2.2f) {                                         // runaway: a safe "whoa" ending
    ktRescue = (int)rnd(2); ktEndT = now; PLAY(J_WHUP);
    ktSay(ktRescue == 0 ? "Whoa! Too fast!" : "A jogger to the rescue!", now);
    return;
  }
  ktPos += ktV * 1.4667f * dt;                                 // mph to feet per second
  for (int i = 0; i < KT_OBJ; i++) if (koK[i] >= 0) {
    if (koK[i] == 1) koX[i] += 5 * dt;                         // the jogger heads downhill too
    if (!koDone[i] && koX[i] <= ktPos) {
      koDone[i] = 1;
      if (koK[i] == 3) { ktBumpT = now; beep(300, 40); }
      else if (ktV <= 10.5f && koRang[i]) { ktSafe++; ktSay("Thanks for the bell!", now); PLAY(J_PICK); }
      else if (ktV <= 10.5f) { ktSafe++; ktSay("Ring the bell!", now); beep(1200, 40); }
      else { ktClose++; ktSay("Too close to people!", now); PLAY(J_NO); }
    }
    if (koX[i] < ktPos - 40) koK[i] = -1;
  }
  while (ktNext < ktPos + 120 && ktNext < ktLen - 30) { ktSpawn(ktNext); ktNext += 140 + rnd(90) - gStep() * 6; }   // half as many people (12/14)
  if (ktPos >= ktLen) { ktEndT = now; ktMade = true; PLAY(J_WIN); ktSay("Bottom of the hill!", now); }
}
void drawAcornKart(int x, int g, uint32_t now, int mood) {
  setFur(fur);
  drawSquirrel(1, x - 2, g - 10, now, 0, mood, 0, 1);         // sitting low in the kart
  cv.fillEllipse(x + 3, g - 12, 26, 9, C_NUT);                // the acorn body
  cv.fillEllipse(x - 20, g - 13, 9, 11, C_CAP);               // its cap is the back of the kart
  for (int i = -26; i <= -14; i += 4) cv.drawLine(x + i, g - 21, x + i + 3, g - 5, C_CAPD);
  cv.drawFastHLine(x - 8, g - 16, 30, C_NUTL);
  cv.fillRect(x + 28, g - 15, 4, 4, C_CAPD);                  // stem = bumper
  for (int k = -1; k <= 1; k += 2) {
    cv.fillCircle(x + k * 16, g - 5, 6, C_DARK); cv.fillCircle(x + k * 16, g - 5, 2, C_DIM);
    int sp = (int)((now / 60) % 4); cv.drawPixel(x + k * 16 + (sp - 2), g - 8, C_DIM);
  }
}
void kartDraw(uint32_t now) {
  useSnapshot();
  int g = ktGround();
  bool w = isWideScreen();
  cv.fillScreen(skyColor());
  float px = ktPxFt();
  int scroll = (int)(ktPos * px);
  // houses across the street
  int hy = g - (w ? 36 : 60);
  for (int i = 0; i < SCR_W / 40 + 2; i++) {
    int x = ((i * 40 - scroll / 3) % (SCR_W + 40) + SCR_W + 40) % (SCR_W + 40) - 40;
    uint16_t c = (i % 3 == 0) ? rgb(200, 190, 160) : (i % 3 == 1) ? rgb(170, 190, 200) : rgb(210, 170, 140);
    cv.fillRect(x, hy - 18, 30, 18, T(c));
    cv.fillTriangle(x - 2, hy - 18, x + 32, hy - 18, x + 15, hy - 30, T(rgb(110, 90, 80)));
    cv.fillRect(x + 12, hy - 9, 6, 9, T(rgb(90, 70, 55)));
  }
  // the road, the curb, the sidewalk, and the hill below
  cv.fillRect(0, hy, SCR_W, g - 12 - hy, T(rgb(80, 80, 85)));
  for (int x = -(scroll % 40); x < SCR_W; x += 40) cv.fillRect(x, hy + (g - 12 - hy) / 2, 16, 2, T(rgb(230, 200, 60)));
  cv.fillRect(0, g - 12, SCR_W, 3, T(rgb(190, 190, 185)));
  cv.fillRect(0, g - 9, SCR_W, 12, T(rgb(200, 195, 185)));
  for (int x = -(scroll % 24); x < SCR_W; x += 24) cv.drawFastVLine(x, g - 9, 12, T(rgb(160, 155, 145)));
  cv.fillRect(0, g + 3, SCR_W, SCR_H - g - 3, T(season == 2 ? rgb(140, 150, 60) : C_GRASS));
  // speed limit signs every 200 feet
  for (int k = 0; k < 6; k++) {
    int sx = (int)((k * 200 + 90 - ktPos) * px) + ktX();
    if (sx < -20 || sx > SCR_W + 20) continue;
    cv.drawFastVLine(sx, g - 40, 30, C_DARK);
    cv.fillRect(sx - 9, g - 54, 19, 22, TFT_WHITE); cv.drawRect(sx - 9, g - 54, 19, 22, C_DARK);
    if (sx - 9 >= 0 && sx + 10 <= SCR_W) textCX("20", sx + 1, g - 46, 1, C_DARK);
  }
  // people and cracks
  for (int i = 0; i < KT_OBJ; i++) if (koK[i] >= 0) {
    int x = (int)((koX[i] - ktPos) * px) + ktX();
    if (x < -30 || x > SCR_W + 30) continue;
    if (koK[i] == 3) { cv.drawLine(x - 6, g - 6, x, g - 2, C_DARK); cv.drawLine(x, g - 2, x + 5, g - 7, C_DARK); continue; }
    static const uint16_t KT_SHIRT[4] = {rgb(255, 220, 0), rgb(120, 230, 40), rgb(255, 140, 0), rgb(255, 80, 170)};   // bright and easy to see (12/14)
    uint16_t shirt = KT_SHIRT[i % 4];
    cv.fillCircle(x, g - 31, 5, C_DARK); cv.fillRect(x - 4, g - 28, 9, 14, C_DARK);                 // dark outline behind head and body
    if (koK[i] == 0) drawJogger(x, g - 1, (now / 400) % 2, shirt);
    else if (koK[i] == 1) drawJogger(x, g - 1, (now / 160) % 2, shirt);
    else { drawWalkerDog(x, g - 1, (now / 300) % 2, 1); cv.fillRect(x - 3, g - 27, 7, 12, shirt); }
    if (koRang[i] && !koDone[i]) drawBubble(x, g - 50, "OK!");
  }
  // the finish: a big leaf pile or hedge waits only for runaways
  int kx = ktX();
  bool bump = ktBumpT && since(now, ktBumpT) < 200;
  int ky = g - 1 - (bump ? 2 : 0);
  if (ktRescue >= 0 && ktEndT) {
    float rp = clampf(since(now, ktEndT) / 1200.0f, 0, 1);
    if (ktRescue == 0) {
      int pxl = kx + 20;
      uint16_t c1 = lSeason == 2 ? rgb(210, 110, 40) : rgb(50, 120, 60), c2 = lSeason == 2 ? rgb(230, 170, 60) : rgb(70, 150, 70);
      cv.fillEllipse(pxl, g - 6, 26, 14, c1); cv.fillEllipse(pxl + 6, g - 12, 16, 9, c2);
      drawAcornKart(kx + (int)(rp * 18), ky, now, 2);
      cv.fillEllipse(pxl, g - 4, 24, 8, c1);
      for (int i = 0; i < 8; i++) drawLeaf(pxl - 20 + i * 6, g - 20 - (int)(sinf(rp * 3.14f + i) * 14), c2);
    } else {
      drawAcornKart(kx, ky, now, 2);
      drawJogger(kx + 26 - (int)(rp * 6), g - 1, (now / 160) % 2, rgb(80, 170, 120));
    }
    drawSayBox(ktRescue == 0 ? "Whooopsies! You OK, little guy?" : "Gotcha! Whooopsies! You OK, little guy?", 26);
  } else {
    drawAcornKart(kx, ky, now, ktV > 20 ? 2 : 0);
    if (ktV > 14) for (int i = 0; i < 3; i++) cv.drawFastHLine(kx - 34 - i * 6, g - 18 + i * 5, 10, TFT_WHITE);
    if (since(now, ktBellT) < 400) drawBubble(kx + 10, g - 46, "Ding!");
  }
  // HUD: speedometer (green 8-15, yellow 15-20, red line at 20) and the brake heat meter
  cv.fillRect(0, 0, SCR_W, w ? 22 : 30, C_MENU);
  char b[24]; snprintf(b, sizeof(b), "%d", (int)(ktV + 0.5f));
  uint16_t sc = ktV > 20 ? C_RED : ktV > 15 ? TFT_YELLOW : ktV >= 8 ? TFT_GREEN : C_CREAM;
  textAt(b, 4, 3, 2, sc); textAt("mph", 30, 9, 1, C_DIM);
  int mx = 54, mw = (w ? SCR_W / 2 : SCR_W - 60), my = 4;
  float fs = mw / 30.0f;
  cv.fillRect(mx, my, mw, 6, rgb(60, 60, 60));
  cv.fillRect(mx + (int)(8 * fs), my, (int)(7 * fs), 6, rgb(40, 160, 60));
  cv.fillRect(mx + (int)(15 * fs), my, (int)(5 * fs), 6, rgb(200, 180, 40));
  cv.fillRect(mx + (int)(20 * fs), my, mw - (int)(20 * fs), 6, rgb(150, 40, 40));
  cv.drawFastVLine(mx + (int)(20 * fs), my - 2, 10, C_RED);
  cv.fillTriangle(mx + (int)(clampf(ktV, 0, 30) * fs) - 3, my + 10, mx + (int)(clampf(ktV, 0, 30) * fs) + 3, my + 10, mx + (int)(clampf(ktV, 0, 30) * fs), my + 6, TFT_WHITE);
  int hx = w ? SCR_W / 2 + 64 : 54, hyy = w ? 4 : 17, hw = w ? SCR_W / 2 - 70 : SCR_W - 60;
  textR("BRAKES", hx - 3, hyy, 1, ktFade ? C_RED : C_DIM);
  cv.drawRect(hx, hyy, hw, 7, C_CREAM);
  cv.fillRect(hx + 1, hyy + 1, (int)((hw - 2) * ktHeat / 100), 5, ktFade ? C_RED : ktHeat > 70 ? C_ORANGE : rgb(120, 170, 220));
  int pw = SCR_W - 6, pyy = w ? 18 : 27; cv.drawFastHLine(3, pyy, pw, C_DIM);
  cv.fillCircle(3 + (int)(pw * clampf(ktPos / ktLen, 0, 1)), pyy, 2, C_GOLD);
  uint32_t el = since(now, gT0);
  if (el < KT_INTRO) drawSayBox("Let gravity pull you to 15, squeeze the brakes to about 8 to 10, then let go. Repeat! Slow to 10 for people.", w ? 30 : 40);
  else if (ktMsgT && since(now, ktMsgT) < 1100 && !(ktRescue >= 0 && ktEndT)) textC(ktMsg, w ? 30 : 40, 1, TFT_YELLOW);
  gameHelp(isWideScreen() ? DEV("Space: brake  \x1A: bell", "FRONT: brake (tap tap!) SIDE: bell") : DEV("Spc brake  \x1A bell", "FRONT brake SIDE bell"));
}
// ============================================================ BATTERY (Field Test lessons, 12/13-12/14)
// The StickS3's 250 mAh battery: 3 h 55 m with the screen on dim, and from 20% to 0% in only 12 minutes.
// So the warning comes at 25% (about 30 min left), and at 10% the squirrel "passes out" and naps
// (save + deep sleep) so the pet is safe. No battery talk in the game: the squirrel is just really tired.
// Plugged in = USB volts over 4000 mV held for 1.5 s (never isCharging(): it lies at 100%).

bool readPlugged(uint32_t now) {
  int v = M5.Power.getVBUSVoltage();
  if (v > 4000) { if (!vbusHighSince) vbusHighSince = now; return since(now, vbusHighSince) >= 1500; }
  vbusHighSince = 0;
  return false;
}

void gameEndQuiet() {                                   // the game just stops (no card); nuts already earned are kept
  int n = gameProgressNuts();
  gOver = true;
  if (n > 0) addNuts(imin(n, gameCap(gId)), false);
  useLiveScene();
  mode = M_MAIN;
}

void passOutAndNap() {
  static const char* const tMAIN[4] = {
    "$ fell asleep standing up! Zzz...",
    "$ passed out face-first in the leaves! Zzz...",
    "$ is snoring into an acorn! Zzz...",
    "$ curled up right where %s stood. Zzz..."};
  static const char* const tACT[4] = {"eating", "washing up", "napping", "exploring"};
  char raw[120], msg[120];
  if (stage < 1 || dead) snprintf(raw, sizeof(raw), "Everything is getting very sleepy... Zzz...");
  else if (mode == M_GAME) snprintf(raw, sizeof(raw), "$ passed out right in the middle of the game! Zzz...");
  else if (mode == M_ACT && actKind >= 0 && actKind < 4) snprintf(raw, sizeof(raw), "$ passed out right in the middle of %s! Zzz...", tACT[actKind]);
  else { int k = (int)rnd(4); snprintf(raw, sizeof(raw), tMAIN[k], heShe()); }
  fillText(raw, msg, sizeof(msg));
  if (mode == M_GAME) gameEndQuiet();                    // nothing half-finished is saved
  stopMusic();
  wakeUp(nowMs());
  applyBrightVal(BRI_VAL[clampi(briIdx, 1, 4)]);
  cv.fillScreen(C_MENU);
  cv.fillRoundRect(6, 6, SCR_W - 12, SCR_H - 12, 8, C_CREAM);
  textC("Zzz...", 16, 2, C_DARK);
  drawWrap(msg, SCR_W / 2, isWideScreen() ? 44 : 52, 1, C_DARK, SCR_W - 24);
  textC("Plug me in!", SCR_H - 24, 1, C_DIM);
  cv.pushSprite(0, 0);
  PLAY(J_REST);
  uint32_t t0 = millis();                                // millis(), not nowMs(): nowMs() holds still during a loop pass
  while (since(millis(), t0) < 3500) { soundTick(millis()); delay(10); }
  goDeepSleep();
}

void batteryTick(uint32_t now) {
  if ((int32_t)(now - battNextMs) < 0) return;
  battNextMs = now + 250;                                // plug check often (it needs 1.5 s steady), the % every ~10 s
  pluggedIn = readPlugged(now);
  blTick(now);                                           // the battery log (12/14)
  if (pluggedIn) { battWarned = false; battLowReads = battNapReads = 0; return; }
  if ((int32_t)(now - battPctNext) < 0) return;
  battPctNext = now + 10000;
  int b = M5.Power.getBatteryLevel();
  if (b < 0) return;                                     // no reading: never act on a bad read
  battNapReads = (b <= LOWBATT_NAP) ? battNapReads + 1 : 0;
  battLowReads = (b <= LOWBATT_WARN) ? battLowReads + 1 : 0;
  bool safeToNap = mode != M_WIPE && mode != M_CONFIRM && mode != M_SECRET;
  if (battNapReads >= 2 && safeToNap) { passOutAndNap(); return; }   // two reads in a row, so one glitch can't do it
  if (battLowReads >= 2 && !battWarned) {
    battWarned = true;
    char b2[110];
    if (stage >= 1 && !dead) snprintf(b2, sizeof(b2), "$ can barely keep %s eyes open. Time for bed soon!", hisHer());
    else snprintf(b2, sizeof(b2), "Everything is getting sleepy. Time for bed soon!");
    queueCard("So sleepy...", b2, "Plug me in!", 0, 0);
    wakeUp(now);
    PLAY(J_REST);                                        // a big yawn
  }
}

// ============================================================ BATTERY LOG (12/14, his pick: both a PC log and a page)
// Every 5 minutes (and when it's plugged in or unplugged) one row is saved: time, %, volts,
// plugged in or not, and the screen (on / dim / dark). 360 rows = about 30 hours, kept in
// 12 small NVS chunks so a save only writes 240 bytes. Plugged into the PC, type "log" in the
// Serial Monitor (115200) and the whole log prints as a CSV. The STATUS > BATTERY page shows it too.
#define BL_PER 30
#define BL_CH 12
#define BL_N (BL_PER * BL_CH)
#define BL_EVERY_MS 300000UL
struct BLRow { uint32_t t; uint16_t mv; uint8_t pct; uint8_t fl; };   // fl: 1 plugged, 2 dim, 4 dark, 8 first row after power-on
BLRow blBuf[BL_PER];
int blHead = 0, blCount = 0, blChunk = -1;
uint32_t blNextMs = 0;
bool blLastPlug = false, blBootRow = true;
char blCmd[8]; int blCmdN = 0;

void blReset() { blChunk = -1; blNextMs = 0; blBootRow = true; blLastPlug = false; blCmdN = 0; }
void blKey(char* k, int c) { snprintf(k, 6, "c%d", c); }
void blReadChunk(int c, void* out) {                     // (no struct in a signature: the Arduino IDE's auto prototypes)
  memset(out, 0, sizeof(BLRow) * BL_PER);
  char k[6]; blKey(k, c);
  prefs.begin("sgblog", true); prefs.getBytes(k, out, sizeof(BLRow) * BL_PER); prefs.end();
}
void blLoad() {
  int32_t meta[2] = {0, 0};
  prefs.begin("sgblog", true); prefs.getBytes("meta", meta, sizeof(meta)); prefs.end();
  blHead = clampi(meta[0], 0, BL_N - 1); blCount = clampi(meta[1], 0, BL_N);
  blChunk = blHead / BL_PER; blReadChunk(blChunk, blBuf);
}
void blAdd(uint32_t now) {
  BLRow r;
  r.t = epochNow();
  int mv = M5.Power.getBatteryVoltage(); r.mv = (uint16_t)clampi(mv, 0, 6000);
  int b = M5.Power.getBatteryLevel(); r.pct = (uint8_t)clampi(b, 0, 100);
  r.fl = (pluggedIn ? 1 : 0) | (dimmed ? 2 : 0) | (screenDark ? 4 : 0) | (blBootRow ? 8 : 0);
  blBootRow = false;
  int c = blHead / BL_PER;
  if (c != blChunk) { blChunk = c; memset(blBuf, 0, sizeof(blBuf)); }   // a new chunk starts over the oldest rows
  blBuf[blHead % BL_PER] = r;
  char k[6]; blKey(k, c);
  blHead = (blHead + 1) % BL_N; blCount = imin(blCount + 1, BL_N);
  int32_t meta[2] = {blHead, blCount};
  prefs.begin("sgblog", false); prefs.putBytes(k, blBuf, sizeof(blBuf)); prefs.putBytes("meta", meta, sizeof(meta)); prefs.end();
  blNextMs = now + BL_EVERY_MS;
}
BLRow blRow;                                             // blGet() puts the row here
bool blGet(int back) {                                   // back = 0 is the newest row
  if (back < 0 || back >= blCount) return false;
  int idx = ((blHead - 1 - back) % BL_N + BL_N) % BL_N;
  int c = idx / BL_PER;
  if (c == blChunk) { blRow = blBuf[idx % BL_PER]; return true; }
  static BLRow tmp[BL_PER]; static int tmpC = -1; static int tmpHead = -1;
  if (tmpC != c || tmpHead != blHead) { blReadChunk(c, tmp); tmpC = c; tmpHead = blHead; }
  blRow = tmp[idx % BL_PER];
  return true;
}
void blTick(uint32_t now) {
  if (blChunk < 0) blLoad();
  if (blNextMs == 0 || pluggedIn != blLastPlug || (int32_t)(now - blNextMs) >= 0) { blLastPlug = pluggedIn; blAdd(now); }
#ifndef SG_TEST
  while (Serial.available()) {                           // "log" from the PC prints the whole log
    char ch = (char)Serial.read();
    if (ch == '\n' || ch == '\r') {
      blCmd[blCmdN] = 0;
      if (blCmdN && (strstr(blCmd, "log") || strstr(blCmd, "LOG"))) blDump();
      blCmdN = 0;
    } else if (blCmdN < 7) blCmd[blCmdN++] = ch;
  }
#endif
}
void blDump() {
#ifndef SG_TEST
  Serial.println("SQUIRRELGOTCHI BATTERY LOG");
  Serial.println("row,time_s,minutes_from_first,battery_pct,battery_mv,plugged,screen,power_on");
  BLRow r0; uint32_t t0 = 0; if ((blGet(blCount - 1) && ((r0 = blRow), true))) t0 = r0.t;
  for (int i = blCount - 1, n = 1; i >= 0; i--, n++) {
    BLRow r; if (!(blGet(i) && ((r = blRow), true))) continue;
    Serial.printf("%d,%lu,%.1f,%d,%d,%d,%s,%d\n", n, (unsigned long)r.t, (r.t >= t0 ? (r.t - t0) : 0) / 60.0f, r.pct, r.mv,
                  (r.fl & 1) ? 1 : 0, (r.fl & 4) ? "dark" : (r.fl & 2) ? "dim" : "on", (r.fl & 8) ? 1 : 0);
  }
  Serial.println("END");
#endif
}

// ---- STATUS > BATTERY page (grown-up info; the squirrel itself never talks about batteries)
void fmtHM(char* out, int cap, uint32_t s) { uint32_t m = s / 60; if (m >= 60) snprintf(out, cap, "%luh %02lum", (unsigned long)(m / 60), (unsigned long)(m % 60)); else snprintf(out, cap, "%lu min", (unsigned long)m); }
void drawBatteryPage(uint32_t now) {
  bool w = isWideScreen();
  char b[48], t1[16];
  int pct = M5.Power.getBatteryLevel(), mv = M5.Power.getBatteryVoltage();
  int y = 30;
  snprintf(b, sizeof(b), "Now: %d%%  %d.%02d V", clampi(pct, 0, 100), mv / 1000, (mv % 1000) / 10); textAt(b, 12, y, 1, C_GOLD); y += 12;
  // walk back to the last unplug (rows in time order, same power-on run)
  BLRow nw; bool have = (blGet(0) && ((nw = blRow), true));
  int un = -1;                                           // oldest row of the current unplugged stretch
  if (have && !pluggedIn) {
    BLRow prev = nw;
    for (int i = 0; i < blCount; i++) { BLRow r; if (!(blGet(i) && ((r = blRow), true))) break; if ((r.fl & 1) || r.t > prev.t) break; un = i; prev = r; if (r.fl & 8) break; }
  }
  if (pluggedIn) { textAt("Plugged in", 12, y, 1, TFT_GREEN); y += 12; textAt("Charging", 12, y, 1, C_CREAM); y += 12; }
  else if (un >= 0) {
    BLRow first; (blGet(un) && ((first = blRow), true));
    uint32_t el = epochNow() >= first.t ? epochNow() - first.t : 0;
    fmtHM(t1, sizeof(t1), el); snprintf(b, sizeof(b), "Unplugged %s", t1); textAt(b, 12, y, 1, C_CREAM); y += 12;
    float hrs = (nw.t - first.t) / 3600.0f; int drop = (int)first.pct - (int)nw.pct;
    if (hrs >= 0.25f && drop >= 2) {
      float rate = drop / hrs;                            // % per hour, from this run
      int left = imax(0, clampi(pct, 0, 100) - LOWBATT_NAP);
      fmtHM(t1, sizeof(t1), (uint32_t)(left / rate * 3600)); snprintf(b, sizeof(b), "About %s left", t1);
      textAt(b, 12, y, 1, C_CREAM);
    } else textAt("Measuring...", 12, y, 1, C_DIM);
    y += 12;
  } else { textAt("Unplugged", 12, y, 1, C_CREAM); y += 12; textAt("Measuring...", 12, y, 1, C_DIM); y += 12; }
  // the little graph: up to the last 6 hours (72 rows)
  int gx = 12, gw = SCR_W - 24, gy = y + 6, gh = w ? SCR_H - gy - 30 : 60;
  cv.drawRect(gx, gy, gw, gh, C_DIM);
  for (int k = 1; k < 4; k++) cv.drawFastHLine(gx + 1, gy + gh * k / 4, gw - 2, rgb(40, 60, 45));
  int n = imin(blCount, 72);
  int lx = -1, ly = -1;
  for (int i = n - 1; i >= 0; i--) {
    BLRow r; if (!(blGet(i) && ((r = blRow), true))) continue;
    int x = gx + 1 + (n <= 1 ? gw - 3 : (gw - 3) * (n - 1 - i) / (n - 1));
    int yy = gy + gh - 2 - (gh - 3) * r.pct / 100;
    uint16_t c = (r.fl & 1) ? TFT_GREEN : r.pct <= LOWBATT_WARN ? C_RED : C_GOLD;
    if (lx >= 0) cv.drawLine(lx, ly, x, yy, c); else cv.drawPixel(x, yy, c);
    lx = x; ly = yy;
  }
  textAt(n >= 72 ? "Last 6 hours" : "Since the log began", gx, gy + gh + 3, 1, C_DIM);
  snprintf(b, sizeof(b), "%d saved", blCount);
  if (w) textR(b, gx + gw, gy + gh + 3, 1, C_DIM); else textAt(b, gx, gy + gh + 14, 1, C_DIM);
}
// ============================================================ MEET-UP (Bluetooth, 12/16, his idea)
// MENU > MEET-UP looks for other Squirrelgotchis nearby for 5 minutes, then Bluetooth turns off.
// Each device sends a tiny Bluetooth "hello" (no pairing, no connection) with its squirrel's name,
// fur, age, the games it knows and the wardrobe it owns, and listens for others.
// When two squirrels meet: the friend visits your screen, teaches ONE game yours doesn't know
// (never Squirrel Hunter XP's two), and gives ONE wardrobe item yours doesn't have
// (never the legendary ones). Once a day per friend. Uses the NimBLE-Arduino library.
#define MEET_MS   300000UL
#define MEET_LEN  26                                     // 21 squirrel bytes + 5 link-game bytes (18g)
#define MEET_FRIENDS 8
#ifndef SG_TEST
#include <NimBLEDevice.h>
#endif

volatile uint8_t meetQ[4][MEET_LEN];                     // filled by the Bluetooth task, read by the game
volatile int meetQHead = 0, meetQTail = 0;
uint32_t meetEnd = 0;
int meetSeenN = 0;
char meetSeen[4][40];                                    // what happened, for the meet-up screen
struct MeetFriend { uint32_t id; int16_t day; };
MeetFriend meetFriends[MEET_FRIENDS];
bool meetFriendsLoaded = false;

uint32_t meetMyId() {
#ifdef SG_TEST
  return 0xC0FFEE01u ^ (uint32_t)fam.famSeed;
#else
  uint64_t mac = ESP.getEfuseMac();
  return hsh((uint32_t)mac ^ (uint32_t)(mac >> 32), fam.famSeed) | 1u;
#endif
}
void meetPacket(uint8_t* p) {                            // what this squirrel says to others
  uint32_t id = meetMyId();
  p[0] = 0xFF; p[1] = 0xFF; p[2] = 'S'; p[3] = 'Q'; p[4] = 2;     // version 2: has the link part
  memcpy(p + 5, &id, 4);
  p[9] = (uint8_t)nameIdx; p[10] = (uint8_t)fur; p[11] = (uint8_t)stage; p[12] = (uint8_t)isGirl;
  uint32_t kn = pet.known, ow = pet.owned;
  memcpy(p + 13, &kn, 4); memcpy(p + 17, &ow, 4);
  p[21] = lkMyG; p[22] = lkMyS; p[23] = lkMyN; p[24] = (uint8_t)(lkMyV & 255); p[25] = (uint8_t)(lkMyV >> 8);
}
void meetPush(const uint8_t* d) {                        // called from the Bluetooth task
  peerStore(d);                                          // link games read the friend's latest packet
  int nx = (meetQHead + 1) & 3;
  if (nx == meetQTail) return;                           // full: it will be heard again next time
  for (int i = 0; i < MEET_LEN; i++) meetQ[meetQHead][i] = d[i];
  meetQHead = nx;
}

#ifndef SG_TEST
class SgScanCB : public NimBLEScanCallbacks {
  void onResult(const NimBLEAdvertisedDevice* dev) override {
    if (!dev->haveManufacturerData()) return;
    std::string m = dev->getManufacturerData();
    if (m.size() < MEET_LEN) return;
    const uint8_t* b = (const uint8_t*)m.data();
    if (b[0] != 0xFF || b[1] != 0xFF || b[2] != 'S' || b[3] != 'Q' || b[4] != 2) return;
    meetPush(b);
  }
};
SgScanCB sgScanCB;
#endif

void bleStart() {
  if (bleOn) return;
#ifndef SG_TEST
  uint8_t p[MEET_LEN]; meetPacket(p);
  NimBLEDevice::init("");
  NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
  NimBLEAdvertisementData ad;
  ad.setFlags(0x06);
  ad.setManufacturerData(std::string((const char*)p, MEET_LEN));
  adv->setAdvertisementData(ad);
  adv->start();
  NimBLEScan* sc = NimBLEDevice::getScan();
  sc->setScanCallbacks(&sgScanCB, true);
  sc->setActiveScan(false);
  sc->setInterval(100); sc->setWindow(80);
  sc->start(0, false);
#endif
  bleOn = true;
}
void bleRefreshAdv() {                                   // the link part changed: say it again
  if (!bleOn) return;
#ifndef SG_TEST
  uint8_t p[MEET_LEN]; meetPacket(p);
  NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
  NimBLEAdvertisementData ad;
  ad.setFlags(0x06);
  ad.setManufacturerData(std::string((const char*)p, MEET_LEN));
  adv->stop();
  adv->setAdvertisementData(ad);
  adv->start();
#endif
}
void bleStop() {
  if (!bleOn) return;
#ifndef SG_TEST
  NimBLEDevice::getScan()->stop();
  NimBLEDevice::getAdvertising()->stop();
  NimBLEDevice::deinit(true);
#endif
  bleOn = false;
}

// friends met (separate from the save, so the save size never changes)
void meetLoadFriends() {
  memset(meetFriends, 0, sizeof(meetFriends));
  prefs.begin("sgmeet", true); prefs.getBytes("f", meetFriends, sizeof(meetFriends)); prefs.end();
  meetFriendsLoaded = true;
}
void meetSaveFriends() { prefs.begin("sgmeet", false); prefs.putBytes("f", meetFriends, sizeof(meetFriends)); prefs.end(); }
int meetDay() { return capPeriod(); }
bool meetAlreadyToday(uint32_t id) {
  if (!meetFriendsLoaded) meetLoadFriends();
  for (int i = 0; i < MEET_FRIENDS; i++) if (meetFriends[i].id == id && meetFriends[i].day == meetDay()) return true;
  return false;
}
void meetRemember(uint32_t id) {
  int slot = -1, oldest = 0;
  for (int i = 0; i < MEET_FRIENDS; i++) {
    if (meetFriends[i].id == id || meetFriends[i].id == 0) { slot = i; break; }
    if (meetFriends[i].day < meetFriends[oldest].day) oldest = i;
  }
  if (slot < 0) slot = oldest;
  meetFriends[slot].id = id; meetFriends[slot].day = (int16_t)meetDay();
  meetSaveFriends();
}

// one friend heard: visit, teach a game, give a gift
void meetHandle(const uint8_t* d) {
  uint32_t id; memcpy(&id, d + 5, 4);
  if (id == meetMyId()) return;
  int fName = clampi(d[9], 0, NAME_COUNT - 1), fFur = d[10], fStage = d[11];
  if (fStage < 1) return;                                // an acorn can't say hello yet
  if (meetAlreadyToday(id)) {
    // #50 (12/16, his find): met again the same trail day -> the friend's squirrel still walks over
    // and stays 1 minute, but no new game, gift or Happy (the once-a-day prizes stay fair)
    bool here = visitUntil && (int32_t)(visitUntil - nowMs()) > 0 && visitFur == fFur;
    visitUntil = nowMs() + 60000; visitFur = fFur;
    if (!here) toast("Your friend came back to say hi!");
    return;
  }
  uint32_t fKnown, fOwned; memcpy(&fKnown, d + 13, 4); memcpy(&fOwned, d + 17, 4);
  meetRemember(id);
  visitUntil = nowMs() + 60000; visitFur = fFur; meetCardFur = fFur;
  // teach one game the friend knows and this squirrel doesn't (fair: not Squirrel Hunter XP's, old enough)
  int cand[NG], nc = 0;
  for (int g = 0; g < NG; g++)
    if (((fKnown >> g) & 1) && !((pet.known >> g) & 1) && GAMES[g].rare != 2 && !retired(g) && GAMES[g].minStage <= stage) cand[nc++] = g;
  int taught = nc ? cand[(int)rnd(nc)] : -1;
  if (taught >= 0) pet.known |= (1u << taught);
  // one gift from the friend's wardrobe (not legendary)
  int gifts[NWARD], ng = 0;
  for (int i = 0; i < NWARD; i++) if (((fOwned >> i) & 1) && !((pet.owned >> i) & 1) && WARD[i].tier != 5) gifts[ng++] = i;
  int gift = ng ? gifts[(int)rnd(ng)] : -1;
  if (gift >= 0) pet.owned |= (1u << gift);
  happy = clampf(happy + 15, 0, 100);
  saveGame();
  char body[200], res[40];
  int n = snprintf(body, sizeof(body), "%s came to visit $!", NAMES[fName]);
  if (taught >= 0) n += snprintf(body + n, sizeof(body) - n, "\nTaught: %s %s", GAMES[taught].line1, GAMES[taught].line2 ? GAMES[taught].line2 : "");
  if (gift >= 0) n += snprintf(body + n, sizeof(body) - n, "\nGift: %s", WARD[gift].name);
  if (taught < 0 && gift < 0) snprintf(body + n, sizeof(body) - n, "\nThey played all afternoon.");
  snprintf(res, sizeof(res), "+15 Happy");
  queueCard("A friend!", body, res, 1, 10);
  PLAY(J_WIN);
  if (meetSeenN < 4) snprintf(meetSeen[meetSeenN++], 40, "%s%s%s", NAMES[fName], taught >= 0 ? ": new game" : ": hi!", gift >= 0 ? " + gift" : "");
}

// ---- MEET-UP is a switch in the menu (his rule, 12/16): pick it to turn it ON, pick it again to
// turn it OFF. It also turns itself off after 5 minutes. It never turns on by itself (battery).
// While it's on you can keep playing; a friend's card shows up when one is found.
void startMeet() {
  if (stage < 1 || dead) { PLAY(J_NO); toast("Hatch the acorn first!"); goMain(); return; }
  meetSeenN = 0; meetQHead = meetQTail = 0;
  meetEnd = nowMs() + MEET_MS;
  bleStart();
  closeMenus();
  toast("MEET-UP on: looking for friends (5 min)");
}
void stopMeet(bool timedOut) {
  bleStop();
  saveGame();
  toast(timedOut ? "MEET-UP off (5 minutes are up)" : "MEET-UP off");
}
void meetTick(uint32_t now) {                            // from the main loop
  while (meetQTail != meetQHead) {
    uint8_t d[MEET_LEN];
    for (int i = 0; i < MEET_LEN; i++) d[i] = meetQ[meetQTail][i];
    meetQTail = (meetQTail + 1) & 3;
    if (bleOn) meetHandle(d);
  }
  if (bleOn && (int32_t)(now - meetEnd) >= 0) stopMeet(true);
}
uint32_t meetLeftS() { return bleOn && (int32_t)(meetEnd - nowMs()) > 0 ? (meetEnd - nowMs()) / 1000 : 0; }
void drawMeetPic(int x, int y, int w, int h, uint32_t now) {     // card picture: your squirrel and the friend
  int cx = x + w / 2, gy = y + h - 6;
  drawOtherSquirrel(cx, gy, now, meetCardFur, 4, 1);      // the friend who visited
  drawHeart(cx + w / 2 - 12, y + 6, C_RED);
}
// ============================================================ LINK GAMES (12/16, his idea)
// GAMES > LINK GAMES: play a friend's Squirrelgotchi over the MEET-UP Bluetooth (no pairing).
// Each device keeps saying "hello" with a small link part: which game it picked, its state,
// a move counter and a value. Both see the same coin flips and dice because they share a seed
// made from both IDs. The device with the lower ID is player 1 (goes first, is X).
// Games: Link Tic-Tac-Toe, Acorn Tap Race, Two Coins duel, Quick Draw, Trail Race (porcupine dice).
// Prize: Happy for both, a few nuts for the winner (inside the daily allowance).
// the friend's latest hello (written by the Bluetooth task, read by the game)
volatile uint8_t peerBuf[2][MEET_LEN];
volatile int peerIdx = 0;
volatile uint32_t peerMs = 0;
void peerStore(const uint8_t* d) {
  uint32_t id; memcpy(&id, d + 5, 4);
  if (id == meetMyId() || d[11] < 1) return;             // not me, not an acorn
  int w = peerIdx ^ 1;
  for (int i = 0; i < MEET_LEN; i++) peerBuf[w][i] = d[i];
  peerIdx = w; peerMs = nowMs();
}
bool friendNear() { return bleOn && peerMs && since(nowMs(), peerMs) < 10000; }

int lkG = -1, lkPhase = 0;                               // phase 0 waiting, 1 playing, 2 I'm done, 3 result
uint32_t lkSeed = 0, lkPeer = 0, lkT0 = 0, lkDoneT = 0, lkAdvT = 0;
bool lkP1 = false, lkAdvDirty = false;
int fG = 0, fS = 0, fN = 0, fV = 0;                      // friend's link part
int lkResult = 0;                                        // 1 I won, -1 friend won, 0 tie, 2 friend left
// per game
int8_t tBoard[9]; int tCur = 0, tMine = 0, tTheirs = 0, tWin = 0, tLast = 0;
int tapN = 0;
int cdRound = 0, cdScore = 0, cdCall = 0, cdShowT = 0; uint32_t cdRevealT = 0;
int qdRound = 0, qdWins = 0, qdLoss = 0; uint32_t qdStart = 0; int qdMy[5], qdThey[5]; bool qdPressed = false;
int lrMe = 0, lrThem = 0, lrMyRolls = 0, lrTheirRolls = 0, lrLast = 0; uint32_t lrRollT = 0;

void lkSay(int s, int n, int v) {
  if (lkMyS != s || lkMyN != n || lkMyV != v || lkMyG != lkG + 1) { lkMyG = lkG + 1; lkMyS = s; lkMyN = n; lkMyV = v; lkAdvDirty = true; }
}
bool lkReadFriend() {                                    // the friend we're playing (the first one heard)
  if (!peerMs) return false;
  uint8_t d[MEET_LEN];
  int r = peerIdx;
  for (int i = 0; i < MEET_LEN; i++) d[i] = peerBuf[r][i];
  uint32_t id; memcpy(&id, d + 5, 4);
  if (lkPeer && id != lkPeer) return false;
  fG = d[21]; fS = d[22]; fN = d[23]; fV = d[24] | (d[25] << 8);
  return true;
}
uint32_t lkRand(int k) { return hsh(lkSeed, (uint32_t)k * 2654435761u + 7u); }

void startLink(int g) {
  if (!friendNear()) { PLAY(J_NO); toast("No friend nearby. Both turn on MEET-UP."); return; }
  lkG = g; lkPhase = 0; lkPeer = 0; lkResult = 0;
  uint8_t d[MEET_LEN]; int r = peerIdx;
  for (int i = 0; i < MEET_LEN; i++) d[i] = peerBuf[r][i];
  memcpy(&lkPeer, d + 5, 4);
  visitFur = d[10];                                      // the friend's fur, for the race
  lkSay(0, 0, 0);
  if ((int32_t)(meetEnd - nowMs()) < 180000) meetEnd = nowMs() + 180000;   // MEET-UP stays on for the game
  mode = M_LINK; modeStart = nowMs();
}
void lkBegin(uint32_t now) {                             // both picked the same game: go!
  uint32_t me = meetMyId();
  lkP1 = me < lkPeer;
  lkSeed = hsh(me ^ lkPeer, (uint32_t)lkG * 977u + 13u);
  lkPhase = 1; lkT0 = now;
  memset(tBoard, 0, sizeof(tBoard)); tCur = 4; tMine = tTheirs = 0; tWin = 0;
  tapN = 0;
  cdRound = 0; cdScore = 0; cdCall = 0; cdRevealT = 0;
  qdRound = 0; qdWins = qdLoss = 0; qdStart = now + 1500; qdPressed = false;
  for (int i = 0; i < 5; i++) { qdMy[i] = -1; qdThey[i] = -1; }
  lrMe = lrThem = 0; lrMyRolls = lrTheirRolls = 0; lrLast = 0; lrRollT = 0;
  lkSay(1, 0, 0);
  PLAY(J_PICK);
}
void lkFinish(int result) {
  lkResult = result; lkPhase = 3; lkDoneT = nowMs();
  if (result == 1) PLAY(J_WIN); else if (result == -1) PLAY(J_TAP); else PLAY(J_REWARD);
}
void lkEnd() {                                            // back to the squirrel, with a card
  int gain = lkResult == 2 ? 5 : 15;
  happy = clampf(happy + gain, 0, 100);
  int got = lkResult == 1 ? addNuts(3, false) : 0;
  registerPlay();
  char body[120], res[40];
  const char* nm = LK_NAME[lkG];
  if (lkResult == 1) snprintf(body, sizeof(body), "%s\n$ beat a friend!", nm);
  else if (lkResult == -1) snprintf(body, sizeof(body), "%s\nYour friend won this time. Good game!", nm);
  else if (lkResult == 0) snprintf(body, sizeof(body), "%s\nA tie! Good game, friends.", nm);
  else snprintf(body, sizeof(body), "%s\nYour friend went away.", nm);
  if (got > 0) snprintf(res, sizeof(res), "+%d Happy, +%d nuts", gain, got); else snprintf(res, sizeof(res), "+%d Happy", gain);
  lkG = -1; lkMyG = 0; lkMyS = 0; lkMyN = 0; lkMyV = 0; lkAdvDirty = true;
  saveGame();
  goMain();
  queueCard("Link game!", body, res, 1, 10);
}

// ---- Tic-Tac-Toe
int tWinner() {                                          // 1 me, 2 friend, 3 full board, 0 going
  static const int8_t L[8][3] = {{0,1,2},{3,4,5},{6,7,8},{0,3,6},{1,4,7},{2,5,8},{0,4,8},{2,4,6}};
  for (int i = 0; i < 8; i++) { int a = tBoard[L[i][0]]; if (a && a == tBoard[L[i][1]] && a == tBoard[L[i][2]]) return a; }
  for (int i = 0; i < 9; i++) if (!tBoard[i]) return 0;
  return 3;
}
bool tMyTurn() { return ((tMine + tTheirs) % 2 == 0) == lkP1; }
void tUpdate(uint32_t now) {
  if (fS >= 1 && fN > tTheirs && fV < 9 && !tBoard[fV]) { tBoard[fV] = 2; tTheirs = fN; PLAY(J_CLICK); }
  int w = tWinner();
  if (w) { lkSay(2, tMine, tLast); lkFinish(w == 1 ? 1 : w == 2 ? -1 : 0); return; }
  if (!tMyTurn()) return;
  if (evBc) { do { tCur = (tCur + 1) % 9; } while (tBoard[tCur]); PLAY(J_CLICK); }
  if (evAc && !tBoard[tCur]) { tBoard[tCur] = 1; tMine++; tLast = tCur; lkSay(1, tMine, tCur); PLAY(J_PICK);
    if (!tWinner()) { for (int k = 0; k < 9 && tBoard[tCur]; k++) tCur = (tCur + 1) % 9; } }
}
void tDraw(uint32_t now) {
  bool w = isWideScreen();
  int cell = w ? 26 : 32, gx = SCR_W / 2 - cell * 3 / 2, gy = w ? 30 : 56;
  for (int i = 0; i < 9; i++) {
    int x = gx + (i % 3) * cell, y = gy + (i / 3) * cell;
    cv.drawRect(x, y, cell, cell, C_CREAM);
    int cx = x + cell / 2, cy = y + cell / 2, r = cell / 2 - 5;
    bool meX = lkP1;                                     // player 1 is X
    int who = tBoard[i];
    if (who) {
      bool isX = (who == 1) == meX;
      uint16_t col = who == 1 ? C_GOLD : rgb(120, 190, 255);
      if (isX) { cv.drawLine(cx - r, cy - r, cx + r, cy + r, col); cv.drawLine(cx - r + 1, cy - r, cx + r + 1, cy + r, col); cv.drawLine(cx + r, cy - r, cx - r, cy + r, col); cv.drawLine(cx + r + 1, cy - r, cx - r + 1, cy + r, col); }
      else { cv.drawCircle(cx, cy, r, col); cv.drawCircle(cx, cy, r - 1, col); }
    }
    if (i == tCur && tMyTurn() && lkPhase == 1 && (now / 250) % 2) { cv.drawRect(x + 2, y + 2, cell - 4, cell - 4, TFT_YELLOW); cv.drawRect(x + 3, y + 3, cell - 6, cell - 6, TFT_YELLOW); }
  }
  const char* s = lkPhase == 1 ? (tMyTurn() ? (lkP1 ? "Your turn (X)" : "Your turn (O)") : "Friend's turn...") : "";
  textC(s, gy + cell * 3 + 4, 1, tMyTurn() ? TFT_YELLOW : C_DIM);
}

// ---- Acorn Tap Race
void tapUpdate(uint32_t now) {
  int t = (int)since(now, lkT0);
  if (t < 3000) return;                                  // 3, 2, 1
  if (t < 13000) { if (evAc || evBc) { tapN++; lkSay(1, (uint8_t)imin(tapN, 255), tapN); PLAY(J_CLICK); } return; }
  if (lkMyS != 2) lkSay(2, (uint8_t)imin(tapN, 255), tapN);
  if (fS == 2 || since(now, lkT0) > 19000) lkFinish(tapN > fV ? 1 : tapN < fV ? -1 : 0);
}
void tapDraw(uint32_t now) {
  bool w = isWideScreen();
  int t = (int)since(now, lkT0);
  char b[32];
  if (t < 3000) { snprintf(b, sizeof(b), "%d", 3 - t / 1000); textC(b, w ? 50 : 90, 4, TFT_YELLOW); textC("Get ready to tap!", w ? 90 : 140, 1, C_CREAM); return; }
  int left = imax(0, 13000 - t);
  snprintf(b, sizeof(b), "%d.%d s", left / 1000, (left % 1000) / 100); textC(b, w ? 28 : 36, 2, left < 3000 ? C_RED : TFT_YELLOW);
  int y = w ? 54 : 80;
  snprintf(b, sizeof(b), "You: %d", tapN); textC(b, y, 2, C_GOLD);
  snprintf(b, sizeof(b), "Friend: %d", fV); textC(b, y + 24, 2, rgb(120, 190, 255));
  drawSmallAcorn(SCR_W / 2, y + (w ? 56 : 70) - ((tapN % 2) ? 4 : 0), C_NUT);
  if (left > 0) textC(DEV("Tap Enter!", "Tap FRONT!"), SCR_H - 22, 1, C_CREAM);
}

// ---- Two Coins duel (both call the same 5 flips)
static const char* const CD_CALL[3] = {"BOTH HEADS", "BOTH TAILS", "ONE OF EACH"};
void cdFlips(int r, int* a, int* b) { uint32_t h = lkRand(100 + r); *a = h & 1; *b = (h >> 1) & 1; }
void cdUpdate(uint32_t now) {
  if (cdRound >= 5) { if (lkMyS != 2) lkSay(2, 5, cdScore); if (fS == 2 || since(now, lkDoneT) > 8000) lkFinish(cdScore > fV ? 1 : cdScore < fV ? -1 : 0); return; }
  if (cdRevealT) { if (since(now, cdRevealT) > 1600) { cdRevealT = 0; cdRound++; lkSay(cdRound >= 5 ? 2 : 1, cdRound, cdScore); if (cdRound >= 5) lkDoneT = now; } return; }
  if (evBc) { cdCall = (cdCall + 1) % 3; PLAY(J_CLICK); }
  if (evAc) {
    int a, b; cdFlips(cdRound, &a, &b);
    bool right = cdCall == 2 ? a != b : (a == b && a == (cdCall == 0 ? 1 : 0));
    if (right) cdScore += cdCall == 2 ? 1 : 3;
    cdShowT = right; cdRevealT = now; if (right) PLAY(J_REWARD); else PLAY(J_NO);
  }
}
void cdDraw(uint32_t now) {
  bool w = isWideScreen();
  char b[40];
  snprintf(b, sizeof(b), "Flip %d of 5   You: %d", imin(cdRound + 1, 5), cdScore); textC(b, w ? 26 : 32, 1, C_CREAM);
  snprintf(b, sizeof(b), "Friend: flip %d", imin(fN + 1, 5)); textC(b, w ? 36 : 44, 1, rgb(120, 190, 255));
  int cy = w ? 64 : 92;
  if (cdRevealT && cdRound < 5) {
    int a, bb; cdFlips(cdRound, &a, &bb);
    drawCoin(SCR_W / 2 - 16, cy, a, false, 1); drawCoin(SCR_W / 2 + 16, cy, bb, false, 1);
    textC(cdShowT ? "Right!" : "Nope!", cy + 18, 1, cdShowT ? TFT_GREEN : C_RED);
  } else if (cdRound < 5) {
    float sq = cosf(now * 0.012f);
    drawCoin(SCR_W / 2 - 16, cy, 1, false, sq); drawCoin(SCR_W / 2 + 16, cy, 0, false, -sq);
    textC(CD_CALL[cdCall], cy + 20, 2, TFT_YELLOW);
    textC(DEV(". next  Enter call", "SIDE next  FRONT call"), SCR_H - 22, 1, C_CREAM);
  } else textC(w ? "Waiting for your friend..." : "Waiting for friend...", cy, 1, C_DIM);
}

// ---- Quick Draw (5 rounds; the faster press wins, pressing early loses the round)
uint32_t qdWait(int r) { return 1500 + lkRand(200 + r) % 2500; }
void qdUpdate(uint32_t now) {
  if (fS >= 1 && fN > 0 && fN <= 5 && qdThey[fN - 1] < 0) qdThey[fN - 1] = fV;
  if (qdRound >= 5) {
    if (lkMyS != 2) { lkSay(2, 5, (uint16_t)qdMy[4]); lkDoneT = now; }
    bool all = true; for (int i = 0; i < 5; i++) if (qdThey[i] < 0) all = false;
    if (all || since(now, lkDoneT) > 8000) {
      int w = 0, l = 0;
      for (int i = 0; i < 5; i++) { int m = qdMy[i], t = qdThey[i] < 0 ? 9999 : qdThey[i]; if (m < t) w++; else if (t < m) l++; }
      lkFinish(w > l ? 1 : w < l ? -1 : 0);
    }
    return;
  }
  if (qdRound > 0 && fN < qdRound) return;               // wait for the friend to finish the last round
  if (qdStart == 0) { qdStart = now + 800; qdPressed = false; }
  if ((int32_t)(now - qdStart) < 0) return;
  uint32_t nowAt = qdStart + qdWait(qdRound);
  if (!qdPressed && (evAc || evBc)) {
    int react = (int32_t)(now - nowAt) < 0 ? 9999 : (int)(now - nowAt);
    qdMy[qdRound] = react; qdPressed = true; if (react == 9999) PLAY(J_NO); else PLAY(J_PICK);
    qdRound++; lkSay(1, qdRound, (uint16_t)react); qdStart = 0;
    return;
  }
  if (!qdPressed && (int32_t)(now - nowAt) > 3000) { qdMy[qdRound] = 3000; qdRound++; lkSay(1, qdRound, 3000); qdStart = 0; }
}
void qdDraw(uint32_t now) {
  bool w = isWideScreen();
  char b[40];
  int wins = 0, loss = 0;
  for (int i = 0; i < 5; i++) if (qdMy[i] >= 0 && qdThey[i] >= 0) { if (qdMy[i] < qdThey[i]) wins++; else if (qdThey[i] < qdMy[i]) loss++; }
  snprintf(b, sizeof(b), "Round %d of 5   %d - %d", imin(qdRound + 1, 5), wins, loss); textC(b, w ? 26 : 32, 1, C_CREAM);
  int cy = w ? 70 : 110;
  if (qdRound >= 5) { textC(w ? "Waiting for your friend..." : "Waiting for friend...", cy, 1, C_DIM); return; }
  if (qdRound > 0 && fN < qdRound) { textC(w ? "Friend is still drawing..." : "Friend is drawing...", cy, 1, C_DIM); return; }
  if (qdStart == 0 || (int32_t)(now - qdStart) < 0) { textC("Ready...", cy, 2, C_CREAM); return; }
  if ((int32_t)(now - (qdStart + qdWait(qdRound))) < 0) { textC("Wait...", cy, 2, C_CREAM); textC("Don't press yet!", cy + 22, 1, C_DIM); }
  else { cv.fillRoundRect(SCR_W / 2 - 40, cy - 12, 80, 34, 6, C_RED); textC("NOW!", cy - 4, 3, TFT_WHITE); }
  if (qdRound > 0) {
    int m = qdMy[qdRound - 1];
    if (m == 9999) snprintf(b, sizeof(b), "Last: too early!"); else snprintf(b, sizeof(b), "Last: %d ms", m);
    textC(b, SCR_H - 22, 1, C_GOLD);
  }
}

// ---- Trail Race (take turns rolling the porcupine's die, first to 16)
int lrRoll(int t) { return 1 + (int)(lkRand(300 + t) % 6); }
bool lrMyTurn() { return ((lrMyRolls + lrTheirRolls) % 2 == 0) == lkP1; }
void lrUpdate(uint32_t now) {
  while (fS >= 1 && fN > lrTheirRolls && !lrMyTurn() && lrThem < 16) {
    int t = lrMyRolls + lrTheirRolls; lrLast = lrRoll(t); lrThem += lrLast; lrTheirRolls++; lrRollT = now; PLAY(J_TAP);
  }
  if (lrMe >= 16 || lrThem >= 16) { if (lkMyS != 2) lkSay(2, lrMyRolls, lrMe); if (since(now, lrRollT) > 1200) lkFinish(lrMe >= 16 ? 1 : -1); return; }
  if (lrMyTurn() && evAc && since(now, lrRollT) > 600) {
    int t = lrMyRolls + lrTheirRolls; lrLast = lrRoll(t); lrMe += lrLast; lrMyRolls++; lrRollT = now;
    lkSay(1, lrMyRolls, lrMe); PLAY(J_TAP);
  }
}
void lrDraw(uint32_t now) {
  bool w = isWideScreen();
  char b[40];
  int x0 = 14, x1 = SCR_W - 14, y1 = w ? 44 : 60, y2 = y1 + 26;
  for (int i = 0; i <= 16; i++) { int x = x0 + (x1 - x0) * i / 16; cv.fillCircle(x, y1, 2, C_DIM); cv.fillCircle(x, y2, 2, C_DIM); }
  textAt("FINISH", x1 - 30, y1 - 12, 1, C_GOLD);
  setFur(fur); drawSquirrel(1, x0 + (x1 - x0) * imin(lrMe, 16) / 16, y1 + 2, now, 0, 0, 0, 0);
  drawOtherSquirrel(x0 + (x1 - x0) * imin(lrThem, 16) / 16, y2 + 2, now, visitFur, 0, 0);
  snprintf(b, sizeof(b), "You %d   Friend %d", lrMe, lrThem); textC(b, y2 + 10, 1, C_CREAM);
  int dy = y2 + (w ? 40 : 56);
  drawDie(SCR_W / 2, dy, lrLast ? lrLast : 1, 11);
  if (lrMe < 16 && lrThem < 16) textC(lrMyTurn() ? DEV("Your turn: Enter rolls", "Your turn: FRONT rolls") : "Friend is rolling...", dy + 18, 1, lrMyTurn() ? TFT_YELLOW : C_DIM);
}

// ---- the link screen
void updateLink(uint32_t now) {
  lastInput = now;                                        // the screen stays on while you play
  if (lkAdvDirty && since(now, lkAdvT) > 150) { lkAdvDirty = false; lkAdvT = now; bleRefreshAdv(); }
  if (evChord || evTop) { PLAY(J_CLICK); lkG = -1; lkMyG = 0; lkMyS = 0; lkAdvDirty = true; bleRefreshAdv(); openMenu(0); menuSel = MI_LINK_POS; return; }   // #52: back to MENU (LINK GAMES)
  bool heard = lkReadFriend();
  if (lkPhase == 3) { if (since(now, lkDoneT) > 2500 || ((evAc || evBc) && since(now, lkDoneT) > 600)) lkEnd(); return; }
  if (!bleOn || !peerMs || since(now, peerMs) > 8000) { if (lkPhase == 0 && since(now, modeStart) < 8000) return; lkFinish(2); return; }
  if (lkPhase == 0) { if (heard && fG == lkG + 1) lkBegin(now); return; }
  switch (lkG) {
    case 0: tUpdate(now); break;
    case 1: tapUpdate(now); break;
    case 2: cdUpdate(now); break;
    case 3: qdUpdate(now); break;
    default: lrUpdate(now); break;
  }
}
void drawLink(uint32_t now) {
  cv.fillScreen(C_MENU);
  drawTitleBar(LK_NAME[imax(0, lkG)], C_SIGNBAR, -1);
  bool w = isWideScreen();
  if (lkPhase == 0) {
    drawGameIcon(LK_ICON[imax(0, lkG)], SCR_W / 2, w ? 44 : 60, now);
    textC(w ? "Waiting for your friend" : "Waiting for your", w ? 70 : 96, 1, C_CREAM);
    textC(w ? "to pick this game too..." : "friend to pick it...", w ? 80 : 106, 1, C_CREAM);
    if (fG > 0 && fG <= LK_N && fG != lkG + 1) { textC("Friend picked", w ? 96 : 126, 1, rgb(120, 190, 255)); textC(LK_NAME[fG - 1], w ? 106 : 136, 1, rgb(120, 190, 255)); }
    textC(DEV("Esc: back", "FRONT+SIDE: back"), SCR_H - 12, 1, C_DIM);
    return;
  }
  if (lkPhase == 3) {
    const char* s = lkResult == 1 ? "YOU WIN!" : lkResult == -1 ? "FRIEND WINS" : lkResult == 0 ? "TIE!" : "FRIEND LEFT";
    textC(s, w ? 50 : 90, 2, lkResult == 1 ? TFT_YELLOW : C_CREAM);
    return;
  }
  switch (lkG) {
    case 0: tDraw(now); break;
    case 1: tapDraw(now); break;
    case 2: cdDraw(now); break;
    case 3: qdDraw(now); break;
    default: lrDraw(now); break;
  }
}
