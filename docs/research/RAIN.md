# Rain: what the sources say, and what wuBu3D now does

Researched while fixing "rain is on but invisible" (the flag reached the grade, the streaks never reached the eye).

## What the references say

**Streak length is speed times shutter, not a constant.** A 180-degree shutter means each drop smears over half a
frame: `length = speed x (1/2) x frame_time`, aligned with travel direction. Blender weather-FX and Unreal/Niagara
notes both state it the same way ("rain is a 3-sided streak of length = speed x 1/2 frame", "streak length = speed x
shutter, velocity-aligned sprites"). *([blender-skills weather-fx](https://github.com/EL4CTEO/blender-skills/blob/b1b21dfb73bc40b874ebf2aa12645931bfed3523/skills/blender-weather-fx/SKILL.md), [Niagara mapping](https://github.com/apekshik/anyscene/blob/HEAD/unreal_ramen/NIAGARA.md))*

**A sub-pixel streak vanishes.** Both sources warn that thin rain flickers or disappears: a width floor is required
("sprite under a pixel" is listed as the cause of invisible rain). One pixel at 720 wide is not enough; the streaks
need a second, dimmer column to survive the grade and the grain. *([Niagara gotchas](https://github.com/apekshik/anyscene/blob/HEAD/unreal_ramen/NIAGARA.md))*

**Ripples are the part that sells wet ground.** Splash rings are expanding ellipses on the receiving surface, one per
small cell (about 17 cm in the Blender skill, 32 px in the arxiv pipeline), with intensity oscillating and fading as
the ring grows; crests get a subtle white tint around (0.92, 0.96, 1.00). Ground ripples belong to the surface, not to
the particle system. *([autonomous-driving weather paper §8.3](https://arxiv.org/html/2603.26546v3), [blender surface_weather](https://github.com/EL4CTEO/blender-skills/blob/HEAD/skills/blender-weather-fx/SKILL.md))*

**Density is a screen-area property, not a particle count.** Every source that quantifies rain gives density per
cubic metre of emitter volume or per unit area of the receiver, then notes the visual count is a sampling of that --
"visual particle count samples the weather; it never sets the deposited mass". A count chosen without the frame area
in it cannot be right at two different resolutions. *([threejs rain/wet surfaces](https://threejs-skills.com/skills/threejs-rain-snow-and-wet-surfaces.html))*

## What was wrong here

`film_post_rain` asked for `amount * w * h / 2600` streaks: **195 streaks on a 720x1280 frame**, spaced one per 47 px
of width, each one pixel wide at 55 % alpha. That is a few scratches, not weather. The flag and the wet grade both
worked -- the wet grade is measurable (the rain half of THE GREEN sits 6-14 luma levels below the dry half) -- which is
exactly why the defect survived so long: something *was* happening.

## What it does now

- **1131 streaks** at amount 0.55 (one per 700 px of area, cap 5000), so density scales with the frame rather than
  being a fixed count.
- **Two pixels wide**: full alpha in the leading column, 55 % of it in the second.
- **40 % alpha** per streak (was 55), because there are six times as many.
- **56 splash rings**, one per twenty streaks, in the band of floor the camera can see (72-100 % of frame height),
  radius growing from 1 % to 5.2 % of frame height with a 0.30 squash, fading from 0.45 as it spreads.

Measured on THE GREEN frame 615 (close-up) and 680 (wide) by eye, before and after each change: 195 streaks read as
scratches; 1131 read as weather; rings at one per eight streaks read as polka dots (reverted to one per twenty).

**Not yet done, and it is a measured gap:** streak length is still a constant 7.5 % of frame height regardless of
speed, where the sources say it should be `speed x shutter`. Correlating it is a two-line change and is queued behind
the render it would invalidate.
