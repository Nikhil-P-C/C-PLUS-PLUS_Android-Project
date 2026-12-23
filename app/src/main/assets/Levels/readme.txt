#Level: Level-Number

S spawn
W walls
R WallCollisionRect
P Platforms
G Grounds
B Blocks
F Fruits
T Traps
C CheckPoint
O x y variant [FLIP]
    breakable decorative prop, 64x64 px, x y = top-left, anywhere in the level. Not solid. Any slash or the beam
    breaks it; a down slash pogos off it. variant = 1..4. To stand one on a floor whose top is at 704, use y = 640.
      set           1              2              3              4
      MOSS_CAVE     glow mushroom  fern           spore pod      mossy rock
      STONE_CAVE    stalagmite     rubble         crystal        urn
      WOODEN_SHAFT  crate          barrel         lantern        cart wheel
      PLAINS        tall grass     flowers        hay bale       fence
      WOODS         stump          bush           toadstool      log
      MOUNTAIN      cairn          dry shrub      boulder        banner
      PEAK          snowman        ice spikes     snowy bush     stone lantern
      ALIEN         egg            tentacle       console        orb
    O SET name      picks the set for the whole level. Without it the background decides:
                    bright cave = MOSS_CAVE, cave = STONE_CAVE, meadows/sunflower = PLAINS, forest = WOODS,
                    snowy = PEAK, alien levels = ALIEN. (WOODEN_SHAFT and MOUNTAIN always need the line.)
    examples:  O 300 640 1          O 420 640 2 FLIP          O SET WOODEN_SHAFT
D darkness [playerRadius playerSoftness]
    ambient darkness 0..1 for the level + size of the light around the player (default 0.20 100 250)
L x y radius r g b intensity [flicker] [visible]
    light object in world pixels. r g b = 0..255, intensity 0..1, flicker 0..1 (torch wobble), visible 0/1 (glowing core)
    example:  L 600 430 420 255 170 90 1.0 0.35 1

Z TOKEN [TOKEN ...]   (also KEY=VALUE options, all optional)
    ambience / weather for the level. Without a Z line the biome decides (and the D darkness):
      forest / meadows : leaves or petals + wind, fireflies from dusk on (D >= 0.12), sun + lens flare on bright days (D <= 0.15)
      stone cave       : nothing extra (dust motes only)        bright (blue) cave : blue glow-worm fireflies
      cold night       : any level with SNOW and D >= 0.25 gets the northern lights (AURORA) on its own
      There are no daytime flies any more: the only insect is the firefly (FLIES is accepted and means FIREFLIES).
    TOKENS: FIREFLIES PETALS LEAVES WIND RAIN SNOW THUNDER SUNFLARE AURORA STORM (= RAIN THUNDER WIND) NONE AUTO
    A Z line REPLACES the biome defaults. Put AUTO first to keep them, and prefix a token with - to remove it.
    (rain / snow always remove SUNFLARE; rain / thunder always remove AURORA)
    KEY=VALUE options (a flag name with a value switches it on with that strength, =0 switches it off):
      RAIN=0.2..3      rain density          SNOW=0.2..3    snow density        SNOWSIZE=0.5..2.5  flake size
      WIND=n           wind strength (1 = default, 3 = gale). WIND=-2 = strength 2 blowing LEFT. WINDDIR=-1|1 forces a side
      GUST=0..3        gust strength + how often
      ANGLE=-75..75    constant slant of rain/snow in degrees (+ leans right), added to what the wind does
                       (rain falls at the angle the wind pushes it: slight breeze = slight slant, WIND=3 = extreme)
      FOG=0..1         haze (default: a little in rain, more in snow and more still in a blizzard)
      THUNDER=0.2..5   lightning frequency   FIREFLIES=0..3 / LEAVES=0..3 / PETALS=0..3   density
      GLOW=r,g,b       firefly colour
      AURORA=0..2      northern lights brightness (green curtains in the sky, fading to violet at the top; =0 switches them off)
                       automatic on SNOW levels with D >= 0.25; 'Z SNOW AURORA' forces them on a brighter level too.
                       Fog / blizzard haze (FOG=) hides them, and they glow stronger the darker the level is.
      AURORACOLOR=r,g,b  main colour (default 70,255,150)      AURORAY=0.1..0.8  height of the curtains (0 = top of the screen, default 0.34)
      SUNFLARE=0..2    lens flare strength   SUNCOLOR=r,g,b   sun colour
      SUNPOS=x,y       a FIXED sun position on screen, as fractions of the screen (0,0 = top left, 1,1 = bottom right):
                         0.5,0.1 noon, top centre      0.5,0.85 sunset, near the bottom centre      0.9,0.12 top right corner
                       values may leave 0..1 (y=1.0 sun half below the bottom edge, x=-0.05 just outside the left edge)
      SUNPATH=x0,y0,x1,y1   a MOVING sun: where it is at the START and at the END of the level; it slides between them
                       as the player travels, flare ghosts/halo/god rays move with it (SUNPATH=x,y with 2 numbers = SUNPOS)
      SUNPRESET=NOON|MORNING|AFTERNOON|DAWN|SUNSET|DUSK|TRAVEL   ready-made position + colour (SUNCOLOR= overrides the colour)
      SUNSIZE=0.4..3   size of the sun's glow / core / starburst (a low big sunset sun: SUNSIZE=1.6)
      SUNDRIFT=-0.5..0.5   how much the sun follows the camera's vertical travel (default 0.04, 0 = nailed to the sky)
      note: the flare fades with the level's darkness (D line), so a sunset level should not be too dark (D <= 0.3)
      DENSITY=0.25..1.5  scales every particle count    SOUND=0..2  ambience volume of this level (0 = silent)
      STEPS=GRASS|LEAVES|SNOW|PUDDLE|CONCRETE   footstep surface (default: snow > rain=puddle > leaves > grass in forest/meadow > concrete)
    sounds are automatic: rain loop (rain_light_loop) + wind loop follow the weather, a gust whoosh when a gust starts,
    thunder plays on every lightning strike.
    examples:  Z SNOW WIND                  only snow + wind
               Z AUTO RAIN                  biome defaults + rain
               Z AUTO -SUNFLARE             biome defaults, no lens flare
               Z STORM                      rain + lightning + thunder + strong wind
               Z RAIN=1.5 WIND=-2.5 ANGLE=-20   heavy rain slanting hard to the left
               Z SNOW=1.4 WIND=3 GUST=2 FOG=0.4   blizzard
               Z AUTO SUNCOLOR=255,170,110 SUNPATH=0.2,0.3,0.8,0.12   sunset sun that crosses the sky
               Z AUTO SUNPRESET=SUNSET SUNSIZE=1.5   big orange sun low at the bottom centre, fixed
               Z AUTO SUNPOS=0.5,0.1 SUNDRIFT=0   noon sun, top centre, never moves
               Z FIREFLIES=1.5 GLOW=120,220,255   dense blue fireflies
               Z SNOW AURORA                snow + northern lights
               Z SNOW=0.6 AURORA=1.5 AURORACOLOR=90,255,210 WIND=0.4   calm freezing night, strong teal-green aurora
               Z AUTO -AURORA               keep the defaults but no aurora
               Z NONE                       nothing

H x y w h [fadeSeconds] [KEEP] [FORCE] [OPACITY=0..1] [SOFT=px]
    dark room (caves and closed buildings). x y w h = the room in world pixels (cover the whole inside, up to the walls
    and the doorway). The room is solid darkness until the player walks into it: from outside (the corridor, the next
    room, the far side of a wall or blockade) nothing in it can be seen, lights / enemies / particles included. When the
    player steps in, the darkness melts over fadeSeconds (default 0.6). Leaving brings the darkness back.
      KEEP         the room stays revealed after the first visit
      OPACITY=n    how black it is from outside (default 1 = nothing visible, 0.9 = a faint silhouette)
      SOFT=px      the border between the dark room and the lit area is a smooth grey gradient, SOFT = half its
                   width (default 120 -> ~240 px of black > grey > clear centred on the room edge). 0 = almost hard.
      FORCE        also honoured in open-air biomes. WITHOUT it, H lines are ignored in forest / meadows / peaks
                   (open areas never get dark rooms); stone and bright caves honour them automatically.
    The room you spawn in (or respawn into) starts lit. Rooms may touch or overlap. Put one H line per room.
    examples:  H 0 -768 1000 1536                 a stone-cave chamber, 0.6 s fade
               H 1000 -768 1000 1536 1.2 KEEP     slow fade, stays open once visited
               H 400 200 600 500 FORCE OPACITY=0.95   a closed hut inside an open level

E x y ENEMY_TYPE pathStartX pathEndX speed [AERIAL]
    enemy that patrols the horizontal line pathStartX..pathEndX (x should be between them) at speed px/s.
    ground enemies fall onto the floor from y, AERIAL ones fly and hover at y. ENEMY_TYPE = any EnemyType name
    (SPIDER_CHILD, CAVE_RAT, HUNTER_EAGLE, ...). Each enemy picks its attack by distance (see Enemies.cpp).
    example:  E 1200 600 CAVE_RAT 1000 1500 120

I x y w h SPEAKER line one|line two|line three
    interactable (sign / NPC): trigger area x y w h in world px, SPEAKER = one word shown in the name tab
    (underscores become spaces), then the dialog text; each '|' starts a new page.
    Walk into the area, press E (gamepad: north button, touch: tap the "!" bubble) to talk; the same
    button advances the text. The player is held still while a dialog is open.
    example:  I 300 560 64 208 OLD_MAN Welcome, traveler.|Mind the cave ahead.

U x y [w h]
    Asuka's Thursday-only cameo (w h default 64 208, same convention as I lines). On a Thursday (device date) she stands
    there and talks; her lines depend on how many different Thursdays you have met her (saved in asuka.sav). On every
    other day the spot shows a small note you can read instead.
    example:  U 2450 560

Q x y [w h]
    Oreomon & Noobeta, the side-quest givers (w h default 64 208, same as I / U lines). They chat, then the last page offers
    ACCEPT / DENY (left / right + interact, or tap). Accepting picks one of the later levels that has a J line (Pisuke).
    example:  Q 300 560

J x y [radius]
    Pisuke, caged. Only exists in the level the accepted quest picked. Kill every enemy within `radius` px (default 600) to
    open the cage, then talk to him: he gives the "last stand" buff (survive one lethal hit per level, gold diamond under
    the magic bar). Levels that carry a J line must also be listed in pickPisukeLevel() in level/Interactables.cpp (5, 7, 9).
    example:  J 2400 560 500

K x y BOSS_TYPE [phase1Music [phase2Music [phase3Music] [gain]]]
    boss (see level/Bosses.cpp for the 13 types). x y = top-left of its hitbox, it falls onto the floor.
    The fight starts when the player walks into the arena (A); until the boss dies the camera is pinned on the
    arena and the player cannot leave it. Boss music: phase 1 track from the start of the fight, phase 2 track when
    the boss roars at 50% hp, fade out on the kill, the level's own music (M / level_<n>.ogg) returns after ~3 s.
    Phase 3 exists only for the Preacher (falls back to phase 2, then 1).
    Default files: Sound/Music/Boss/<biome>_<mini|main>_phase<1|2|3>.ogg   (biome = moss stone shaft plains woods mountain peak)
    A bare file name = Sound/Music/Boss/<name>; '-' = default for that phase. Missing phase 2 keeps phase 1 playing,
    missing phase 1 keeps the level music playing.
    example:  K 3385 360 PEAK_REX_EMPEROR rex_1.ogg rex_2.ogg 0.9

A x y w h
    boss arena = the rectangle the camera/player are locked to. Must fit one screen (<= 1600 x 720).
    Put it at the end of the level (level width 4000 -> A 2400 0 1600 704).
    The level's exit (C) is hidden and disabled until every boss in the level is dead.