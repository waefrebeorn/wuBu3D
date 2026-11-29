-- film.lua -- the edit, as data, from Lua.
-- The host renders the soundtrack from THIS record and `film_cut --lua` renders the picture from the same record, so
-- the script is the film in both halves. Every field is stated: a shot that omits exposure takes the default, and two
-- descriptions of one film drifting apart on lighting is exactly what made them non-identical the first time.
wu.film_new(24, 8)

wu.film_shot{ set = 0, dur = 1.6, hold = 1, cue = 4, gain = 0.55,
              cx = 0, cy = 0.9, cz = 6.2, lx = 0, ly = 0.7, lz = -2, fov = 58,
              strength = 0.34, dist = 14, sky = 1 }
wu.film_shot{ set = 1, dur = 1.2, hold = 2, cue = 1, gain = 0.85,
              cx = -1.2, cy = 1.1, cz = 3.4, lx = -0.4, ly = 1.0, lz = -3, fov = 58,
              strength = 0.34, dist = 14, sky = 1 }
wu.film_shot{ set = 2, dur = 1.2, hold = 1, cue = 2, gain = 0.70,
              cx = 0.9, cy = 1.5, cz = 4.2, lx = 0, ly = 0.55, lz = -2, fov = 58,
              strength = 0.75, dist = 9, sky = 1 }

-- 4. out on the world, under a sky. Same numbers as film_desc.c's fourth shot: the two records are the same film,
-- and lua_gate is what proves it. The room shots have no background pixel to paint (the wall fills the frame), so
-- this is the shot a backdrop exists for.
wu.film_shot{ set = 3, dur = 2.4, hold = 1, cue = 4, gain = 0.55,
              cx = 0, cy = 1.55, cz = 6.0, lx = 0, ly = 1.40, lz = -8, fov = 58,
              strength = 0.34, dist = 14, sky = 1,
              sky_sun_x = 0.30, sky_sun_y = 0.42, sky_sun_z = -0.85 }

print("declared from Lua: " .. tostring(wu.film_info()))
wu.film_audio("/tmp/wu_lua_film.wav")

-- and something to look at, so the host's PPM is not an empty frame
wu.light(2.0, 4.0, 2.5, 20.0)
wu.prim('box', 'body', 0, 0.6, -2.0, 0.5, 0.55, 0.5, 200, 160, 90)
