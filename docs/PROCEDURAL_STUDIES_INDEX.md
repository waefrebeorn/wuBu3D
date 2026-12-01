# Procedural shader studies — inventory and what each is good for

Source: `github.com/gokayfem/glsl-studies` (MIT, 962 stars, pushed 2026-12-01), surfaced by @dextune.
476 studies in 34 categories, GLSL ES 3.00 / WebGL2. Clone: `/opt/data/shitpost-box/repos/glsl-studies`.

The value here is **named, specific phenomena** — not generic noise. Each file is a single phenomenon with its
parameters, which is exactly the level of description needed to port one to C (`wu_proc_*.c`): pick the phenomenon,
read the file, implement the same features in the same order.

## Priority for this engine (street film, faces, props)

| need | category | study |
|---|---|---|
| asphalt in the road shader | urban | `urban/01_asphalt_aggregate_and_tar_crack.glsl` |
| pavement slabs / kerb wear | wear | `wear/01_directional_scuff_scratches.glsl` |
| shopfront glass and neon reflections | optics, interfaces | `optics/01_fresnel_lens_grooves.glsl` |
| cloth on the cast (shirt, trousers) | textiles | `textiles/01_stockinette_knit_loops.glsl` |
| brick / plaster walls | ceramics, construction | `ceramics/01_crazed_celadon_crackle_glaze.glsl` |
| tree canopy, bark | plants, leaves | `plants/01_bark_lenticels.glsl`, `leaves/01_ginkgo.glsl` |
| skin microrelief on close-ups | skin | `skin/01_skin_microrelief_and_pores.glsl` |

## Full inventory

### animal (13)
- `animal/lib/01_human_iris_fibres_responding_to_pupil_dilation.glsl`
- `animal/lib/02_compound_eye_facets.glsl`
- `animal/lib/03_gecko_toe_pad_lamellae.glsl`
- `animal/lib/04_ridged_butterfly_wing_scales.glsl`
- `animal/lib/05_radial_limpet_shell_ribs.glsl`
- `animal/lib/06_chambered_nautilus_spiral.glsl`
- `animal/lib/07_hinged_bivalve_shell_with_growth_lines.glsl`
- `animal/lib/08_sea_urchin_spine_sockets.glsl`
- `animal/lib/09_beetle_wing_cases_opening_along_a_seam.glsl`
- `animal/lib/10_suction_cup_with_a_deformable_sealing_rim.glsl`
- `animal/lib/11_jointed_insect_antenna.glsl`
- `animal/lib/12_snake_scales.glsl`
- `animal/lib/13_fish_scales.glsl`

### ceramics (10)
- `ceramics/lib/01_crazed_celadon_crackle_glaze.glsl`
- `ceramics/lib/02_tenmoku_oil_spot_glaze.glsl`
- `ceramics/lib/03_kintsugi_gold_lacquer_seam.glsl`
- `ceramics/lib/04_translucent_bone_china_backlit.glsl`
- `ceramics/lib/05_unglazed_terracotta_with_grog.glsl`
- `ceramics/lib/06_hand_blown_glass_seeds_and_striae.glsl`
- `ceramics/lib/07_laminated_safety_glass_spiderweb.glsl`
- `ceramics/lib/08_dichroic_kiln_fused_glass.glsl`
- `ceramics/lib/09_acid_etched_frosted_glass_stencil.glsl`
- `ceramics/lib/10_ash_glaze_drip_over_raw_clay.glsl`

### construction (15)
- `construction/lib/01_dovetail_joint.glsl`
- `construction/lib/02_mortise_and_tenon.glsl`
- `construction/lib/03_scarf_joint.glsl`
- `construction/lib/04_tongue_and_groove_boards.glsl`
- `construction/lib/05_exposed_plywood_plies.glsl`
- `construction/lib/06_lapped_corrugated_sheet.glsl`
- `construction/lib/07_standing_seam_metal_fold.glsl`
- `construction/lib/08_flemish_brick_bond.glsl`
- `construction/lib/09_wedge_shaped_arch_stones.glsl`
- `construction/lib/10_overlapping_slate_shingles.glsl`
- `construction/lib/11_lead_strips_joining_stained_glass.glsl`
- `construction/lib/12_dry_stone_wall.glsl`
- `construction/lib/13_clay_roof_tiles.glsl`
- `construction/lib/14_cobblestones.glsl`
- `construction/lib/15_glass_curtain_wall.glsl`

### deformation (10)
- `deformation/lib/01_hose_kink_with_a_collapsing_bore.glsl`
- `deformation/lib/02_folding_bellows.glsl`
- `deformation/lib/03_soft_contact_flattening.glsl`
- `deformation/lib/04_euler_buckling_thin_strip.glsl`
- `deformation/lib/05_crumpled_foil_developable_ridges.glsl`
- `deformation/lib/06_tensile_necking_and_luders_bands.glsl`
- `deformation/lib/07_tearing_membrane_crack_tip.glsl`
- `deformation/lib/08_torsion_bar_shear_wrinkles.glsl`
- `deformation/lib/09_hertzian_indentation_rim_pileup.glsl`
- `deformation/lib/10_miura_ori_origami_tessellation.glsl`

### electronics (10)
- `electronics/lib/01_rgb_oled_pentile_subpixel_matrix.glsl`
- `electronics/lib/02_crt_aperture_grille_phosphor_stripes.glsl`
- `electronics/lib/03_pcb_solder_mask_and_copper_traces.glsl`
- `electronics/lib/04_silicon_wafer_die_diffraction.glsl`
- `electronics/lib/05_e_ink_microcapsule_stipple.glsl`
- `electronics/lib/06_nixie_tube_stacked_cathode_glow.glsl`
- `electronics/lib/07_monocrystalline_solar_cell_grid.glsl`
- `electronics/lib/08_braided_tinned_copper_shielding.glsl`
- `electronics/lib/09_vfd_vacuum_fluorescent_segments.glsl`
- `electronics/lib/10_fiber_optic_faceplate_bundle.glsl`

### fibres (10)
- `fibres/lib/01_milkweed_seed.glsl`
- `fibres/lib/02_spider_web_dew.glsl`
- `fibres/lib/03_silk_membrane.glsl`
- `fibres/lib/04_torn_paper_edge.glsl`
- `fibres/lib/05_glass_fibre_bundle.glsl`
- `fibres/lib/06_copper_wire_wool.glsl`
- `fibres/lib/07_carbon_fibre_tow.glsl`
- `fibres/lib/08_dry_grass_awns.glsl`
- `fibres/lib/09_hemp_rope_end.glsl`
- `fibres/lib/10_hyphal_mat.glsl`

### foams (10)
- `foams/lib/01_soap_suds_plateau_borders.glsl`
- `foams/lib/02_breaking_sea_foam_lace_web.glsl`
- `foams/lib/03_open_cell_polyurethane_sponge.glsl`
- `foams/lib/04_volcanic_pumice_vesicles.glsl`
- `foams/lib/05_natural_cork_lenticels_and_cells.glsl`
- `foams/lib/06_silica_aerogel_rayleigh_haze.glsl`
- `foams/lib/07_polystyrene_expanded_bead_foam.glsl`
- `foams/lib/08_oil_in_water_emulsion_droplets.glsl`
- `foams/lib/09_acoustic_wedge_micro_foam.glsl`
- `foams/lib/10_cappuccino_microfoam_drainage.glsl`

### food (10)
- `food/lib/01_sourdough_open_crumb_alveoli.glsl`
- `food/lib/02_laminated_croissant_pastry_layers.glsl`
- `food/lib/03_marbled_beef_muscle_and_fat.glsl`
- `food/lib/04_tempered_chocolate_snap_fracture.glsl`
- `food/lib/05_bubbling_broiled_cheese_crust.glsl`
- `food/lib/06_espresso_crema_and_latte_art.glsl`
- `food/lib/07_caramelized_creme_brulee_crack.glsl`
- `food/lib/08_whipped_meringue_ribbon_peaks.glsl`
- `food/lib/09_crystallized_rock_candy_stick.glsl`
- `food/lib/10_deep_fried_blistered_batter.glsl`

### fungi_marine (10)
- `fungi_marine/lib/01_morel_mushroom_honeycomb_cap.glsl`
- `fungi_marine/lib/02_turkey_tail_bracket_fungi.glsl`
- `fungi_marine/lib/03_physarum_slime_mold_vein_network.glsl`
- `fungi_marine/lib/04_sphagnum_moss_star_carpet.glsl`
- `fungi_marine/lib/05_acorn_barnacle_cluster.glsl`
- `fungi_marine/lib/06_translucent_moon_jellyfish_bell.glsl`
- `fungi_marine/lib/07_sea_anemone_tentacle_crown.glsl`
- `fungi_marine/lib/08_bath_sponge_oscula_canals.glsl`
- `fungi_marine/lib/09_iridescent_wet_algal_biofilm.glsl`
- `fungi_marine/lib/10_bioluminescent_mycelial_rhizomorphs.glsl`

### fur (10)
- `fur/lib/01_zebra_flank.glsl`
- `fur/lib/02_rex_rabbit_flank.glsl`
- `fur/lib/03_merino_sheep_fleece.glsl`
- `fur/lib/04_red_fox_brush.glsl`
- `fur/lib/05_lion_mane.glsl`
- `fur/lib/06_musk_ox_skirt.glsl`
- `fur/lib/07_wild_boar_shoulder.glsl`
- `fur/lib/08_sea_otter_coat.glsl`
- `fur/lib/09_polar_bear_coat.glsl`
- `fur/lib/10_porcupine_quills_fur.glsl`

### granular (10)
- `granular/lib/01_dry_sand_avalanche_and_repose.glsl`
- `granular/lib/02_wet_to_dry_sand_capillary_fringe.glsl`
- `granular/lib/03_sorted_shingle_and_pebble_bed.glsl`
- `granular/lib/04_impact_crater_in_flour_powder.glsl`
- `granular/lib/05_soil_horizon_profile_cutaway.glsl`
- `granular/lib/06_glowing_ash_and_charcoal_bed.glsl`
- `granular/lib/07_coarse_sea_salt_hopper_flakes.glsl`
- `granular/lib/08_roasted_coffee_grounds_heap.glsl`
- `granular/lib/09_wind_sorted_ripple_crests.glsl`
- `granular/lib/10_crumbling_dried_clay_clods.glsl`

### ice (11)
- `ice/lib/01_ribbed_icicle_growth.glsl`
- `ice/lib/02_windward_rime_accretion.glsl`
- `ice/lib/03_clear_glaze_around_a_wire.glsl`
- `ice/lib/04_needle_ice_lifting_soil.glsl`
- `ice/lib/05_buried_ice_lenses.glsl`
- `ice/lib/06_pancake_ice_with_raised_rims.glsl`
- `ice/lib/07_snowmelt_sun_cups.glsl`
- `ice/lib/08_penitente_spikes.glsl`
- `ice/lib/09_refrozen_granular_crust.glsl`
- `ice/lib/10_compressed_footprint_with_displaced_snow.glsl`
- `ice/lib/11_meltwater_channels_incised_into_ice.glsl`

### interfaces (17)
- `interfaces/checks/reflection.glsl`
- `interfaces/checks/tumbler.glsl`
- `interfaces/examples/receiver.frag.glsl`
- `interfaces/examples/receiver.vert.glsl`
- `interfaces/examples/render.glsl`
- `interfaces/examples/transport.glsl`
- `interfaces/lib/00_common.glsl`
- `interfaces/lib/01_half_filled_tumbler.glsl`
- `interfaces/lib/02_oil_over_water.glsl`
- `interfaces/lib/03_entrained_bubbles.glsl`
- `interfaces/lib/04_fluted_crystal.glsl`
- `interfaces/lib/05_submerged_lens.glsl`
- `interfaces/lib/06_inverted_air_bell.glsl`
- `interfaces/lib/07_dye_cuvette.glsl`
- `interfaces/lib/08_ripple_dish.glsl`
- `interfaces/lib/09_pendant_drop.glsl`
- `interfaces/lib/10_dispersive_prism.glsl`

### leaves (10)
- `leaves/lib/01_ginkgo.glsl`
- `leaves/lib/02_japanese_maple.glsl`
- `leaves/lib/03_english_oak.glsl`
- `leaves/lib/04_monstera.glsl`
- `leaves/lib/05_lotus.glsl`
- `leaves/lib/06_southern_magnolia.glsl`
- `leaves/lib/07_fern_frond.glsl`
- `leaves/lib/08_olive.glsl`
- `leaves/lib/09_pine_fascicle.glsl`
- `leaves/lib/10_grass_blade.glsl`

### liquids (15)
- `liquids/lib/01_impact_splash_crown.glsl`
- `liquids/lib/02_expanding_capillary_wave_packet.glsl`
- `liquids/lib/03_coalescing_droplet_neck.glsl`
- `liquids/lib/04_rivulet_splitting_around_an_obstacle.glsl`
- `liquids/lib/05_pinned_drop_slipping_down_a_surface.glsl`
- `liquids/lib/06_capillary_bridge_between_solids.glsl`
- `liquids/lib/07_kelvin_ship_wake_behind_a_moving_point.glsl`
- `liquids/lib/08_shoreline_swash_and_retreat.glsl`
- `liquids/lib/09_circular_hydraulic_jump.glsl`
- `liquids/lib/10_liquid_sheet_breaking_into_ligaments.glsl`
- `liquids/lib/11_draining_vortex_funnel.glsl`
- `liquids/lib/12_deep_water_swell.glsl`
- `liquids/lib/13_shore_break.glsl`
- `liquids/lib/14_rain_rings_on_a_pond.glsl`
- `liquids/lib/15_river_riffle_over_cobbles.glsl`

### materials (21)
- `materials/lib/00_common.glsl`
- `materials/lib/00_fibre.glsl`
- `materials/lib/01_feather.glsl`
- `materials/lib/02_brocade.glsl`
- `materials/lib/04_jelly.glsl`
- `materials/lib/05_citrus.glsl`
- `materials/lib/06_thinfilm.glsl`
- `materials/lib/07_endgrain.glsl`
- `materials/lib/08_ferrofluid.glsl`
- `materials/lib/09_frost.glsl`
- `materials/lib/10_opal.glsl`
- `materials/lib/11_honeycomb.glsl`
- `materials/lib/12_kelp.glsl`
- `materials/lib/13_coral.glsl`
- `materials/lib/14_wax.glsl`
- `materials/lib/15_leather.glsl`
- `materials/lib/16_rosette.glsl`
- `materials/lib/17_coiling.glsl`
- `materials/lib/18_dew.glsl`
- `materials/lib/19_damascus.glsl`
- `materials/lib/20_gills.glsl`

### mechanical (11)
- `mechanical/lib/01_mating_screw_threads.glsl`
- `mechanical/lib/02_involute_gear_pair.glsl`
- `mechanical/lib/03_ratchet_and_pawl.glsl`
- `mechanical/lib/04_roller_chain_links.glsl`
- `mechanical/lib/05_toothed_timing_belt.glsl`
- `mechanical/lib/06_closed_end_compression_spring.glsl`
- `mechanical/lib/07_caged_ball_bearing.glsl`
- `mechanical/lib/08_universal_joint.glsl`
- `mechanical/lib/09_telescoping_tube_with_collar.glsl`
- `mechanical/lib/10_cam_and_follower.glsl`
- `mechanical/lib/11_interleaved_hinge_knuckles.glsl`

### metals (10)
- `metals/lib/01_radial_turned_brushed_aluminum.glsl`
- `metals/lib/02_galvanized_zinc_spangle.glsl`
- `metals/lib/03_metallic_flake_clearcoat_car_paint.glsl`
- `metals/lib/04_anodized_titanium_interference_finish.glsl`
- `metals/lib/05_sand_cast_iron_stipple_and_parting_line.glsl`
- `metals/lib/06_powder_coat_orange_peel_texture.glsl`
- `metals/lib/07_engine_turned_perlon_guilloche.glsl`
- `metals/lib/08_electroplated_chrome_blistering.glsl`
- `metals/lib/09_case_hardened_color_bluing.glsl`
- `metals/lib/10_lead_free_solder_fillet_and_flux.glsl`

### minerals (14)
- `minerals/lib/01_agate_slice_with_bands_growing_inward_from_a_cavity.glsl`
- `minerals/lib/02_quartz_points_lining_a_geode.glsl`
- `minerals/lib/03_splitting_mica_sheets.glsl`
- `minerals/lib/04_intergrown_pyrite_cubes.glsl`
- `minerals/lib/05_porous_travertine.glsl`
- `minerals/lib/06_interlocking_granite_grains.glsl`
- `minerals/lib/07_garnet_crystals_embedded_in_schist.glsl`
- `minerals/lib/08_fossil_fragments_in_a_limestone_cut.glsl`
- `minerals/lib/09_crossed_metal_bands_in_an_etched_meteorite.glsl`
- `minerals/lib/10_branching_manganese_stains.glsl`
- `minerals/lib/11_oriented_inclusions_producing_a_star_sapphire.glsl`
- `minerals/lib/12_quartz_cluster.glsl`
- `minerals/lib/13_bismuth_hopper_crystal.glsl`
- `minerals/lib/14_labradorite.glsl`

### optics (11)
- `optics/lib/01_fresnel_lens_grooves.glsl`
- `optics/lib/02_lenticular_view_selector_sheet.glsl`
- `optics/lib/03_ruled_diffraction_grating.glsl`
- `optics/lib/04_corner_cube_retroreflector.glsl`
- `optics/lib/05_frosted_transmissive_diffuser.glsl`
- `optics/lib/06_stress_fringes_between_crossed_polarizers.glsl`
- `optics/lib/07_calcite_double_imaging.glsl`
- `optics/lib/08_graded_index_rod_lens.glsl`
- `optics/lib/09_privacy_microlouver_film.glsl`
- `optics/lib/10_cylindrical_anamorphic_lens.glsl`
- `optics/lib/11_overlapping_blades_of_a_variable_iris.glsl`

### plants (15)
- `plants/lib/01_bark_lenticels.glsl`
- `plants/lib/02_overlapping_bud_scales.glsl`
- `plants/lib/03_pine_cone_opening_with_scale_angle.glsl`
- `plants/lib/04_tendril_coiling_around_a_support.glsl`
- `plants/lib/05_buttress_root_flare.glsl`
- `plants/lib/06_hanging_aerial_roots.glsl`
- `plants/lib/07_recurved_stem_prickles.glsl`
- `plants/lib/08_winged_samara_seed.glsl`
- `plants/lib/09_packed_pomegranate_arils.glsl`
- `plants/lib/10_seed_pod_splitting_along_a_seam.glsl`
- `plants/lib/11_sunflower_seed_head_packing.glsl`
- `plants/lib/12_birch_bark.glsl`
- `plants/lib/13_pine_bark_plates.glsl`
- `plants/lib/14_rose_petals.glsl`
- `plants/lib/15_strawberry.glsl`

### print (11)
- `print/lib/01_folded_paper_crease_with_sheet_thickness.glsl`
- `print/lib/02_corrugated_cardboard_cutaway.glsl`
- `print/lib/03_translucent_watermark.glsl`
- `print/lib/04_letterpress_impression_with_ink_squeeze.glsl`
- `print/lib/05_offset_halftone_rosette.glsl`
- `print/lib/06_misregistered_colour_separations.glsl`
- `print/lib/07_watercolor_pigment_gathering_at_a_drying_edge.glsl`
- `print/lib/08_watercolor_backrun_bloom.glsl`
- `print/lib/09_graphite_catching_on_paper_tooth.glsl`
- `print/lib/10_dry_brush_bristle_skips.glsl`
- `print/lib/11_combed_marbling_bands.glsl`

### sculpt (33)
- `sculpt/examples/curved_finish.glsl`
- `sculpt/examples/tool_studies.glsl`
- `sculpt/lib/00_common.glsl`
- `sculpt/lib/00_fibre.glsl`
- `sculpt/lib/01_terrace.glsl`
- `sculpt/lib/02_polish.glsl`
- `sculpt/lib/03_crater.glsl`
- `sculpt/lib/04_mudcrack.glsl`
- `sculpt/lib/05_hammered.glsl`
- `sculpt/lib/06_scales.glsl`
- `sculpt/lib/07_knurl.glsl`
- `sculpt/lib/08_panels.glsl`
- `sculpt/lib/09_strata.glsl`
- `sculpt/lib/10_weave.glsl`
- `sculpt/lib/11_claystrips.glsl`
- `sculpt/lib/12_facetnoise.glsl`
- `sculpt/lib/13_chiseledge.glsl`
- `sculpt/lib/14_trimfacet.glsl`
- `sculpt/lib/15_fracture.glsl`
- `sculpt/lib/16_damgroove.glsl`
- `sculpt/lib/17_weldbead.glsl`
- `sculpt/lib/18_peellayer.glsl`
- `sculpt/lib/19_gyroidinfill.glsl`
- `sculpt/lib/20_wrinkle.glsl`
- `sculpt/lib/21_edge_finish.glsl`
- `sculpt/lib/22_local_scrape.glsl`
- `sculpt/lib/23_profile_engrave.glsl`
- `sculpt/lib/24_outline_stamp.glsl`
- `sculpt/lib/25_stepped_pocket.glsl`
- `sculpt/lib/26_fitted_inlay.glsl`
- `sculpt/lib/27_pinch_crease.glsl`
- `sculpt/lib/28_scallop_gouge.glsl`
- `sculpt/operators/cylinder_coating.glsl`

### skin (10)
- `skin/lib/01_skin_microrelief_and_pores.glsl`
- `skin/lib/02_knuckle_flexion_creases.glsl`
- `skin/lib/03_fingernail_plate_and_cuticle.glsl`
- `skin/lib/04_goosebumps_piloerection.glsl`
- `skin/lib/05_subdermal_veins_under_thin_skin.glsl`
- `skin/lib/06_tooth_enamel_perikymata_and_dentin.glsl`
- `skin/lib/07_trabecular_spongy_bone_cutaway.glsl`
- `skin/lib/08_wet_sweat_beads_on_skin.glsl`
- `skin/lib/09_healed_scar_and_callus_transition.glsl`
- `skin/lib/10_lip_vermilion_border_and_fissures.glsl`

### terrain (30)
- `terrain/lib/01_glacial_trough.glsl`
- `terrain/lib/02_dune_sea.glsl`
- `terrain/lib/03_bedded_canyon.glsl`
- `terrain/lib/04_clay_badlands.glsl`
- `terrain/lib/05_basalt_headland.glsl`
- `terrain/lib/06_tower_karst.glsl`
- `terrain/lib/07_braided_outwash.glsl`
- `terrain/lib/08_tidal_marsh.glsl`
- `terrain/lib/09_granite_tarn.glsl`
- `terrain/lib/10_polygon_tundra.glsl`
- `terrain/lib/11_impact_crater.glsl`
- `terrain/lib/12_folded_hogbacks.glsl`
- `terrain/lib/13_scoria_breach.glsl`
- `terrain/lib/14_reef_pass.glsl`
- `terrain/lib/15_evaporite_salar.glsl`
- `terrain/lib/16_yardang_corridor.glsl`
- `terrain/lib/17_sinter_steps.glsl`
- `terrain/lib/18_sulfide_vents.glsl`
- `terrain/lib/19_rift_front.glsl`
- `terrain/lib/20_avalanche_runout.glsl`
- `terrain/lib/21_chalk_coombes.glsl`
- `terrain/lib/22_prairie_potholes.glsl`
- `terrain/lib/23_redwood_ravine.glsl`
- `terrain/lib/24_tepui_cloud_forest.glsl`
- `terrain/lib/25_lateritic_savanna.glsl`
- `terrain/lib/26_autumn_drumlins.glsl`
- `terrain/lib/27_birch_peat_upland.glsl`
- `terrain/lib/28_corniced_ridge.glsl`
- `terrain/lib/29_spruce_ice_lake.glsl`
- `terrain/lib/30_pressure_ice.glsl`

### textiles (15)
- `textiles/lib/01_stockinette_knit_loops.glsl`
- `textiles/lib/02_cable_knit_crossings.glsl`
- `textiles/lib/03_crochet_chain.glsl`
- `textiles/lib/04_bobbin_lace_junctions.glsl`
- `textiles/lib/05_terry_cloth_loop_pile.glsl`
- `textiles/lib/06_satin_stitch_embroidery_following_a_contour.glsl`
- `textiles/lib/07_zipper_teeth_and_slider.glsl`
- `textiles/lib/08_two_thread_lockstitch_seam.glsl`
- `textiles/lib/09_quilted_batting_between_stitches.glsl`
- `textiles/lib/10_woven_selvedge.glsl`
- `textiles/lib/11_unraveling_knit_with_a_dropped_stitch.glsl`
- `textiles/lib/12_velvet.glsl`
- `textiles/lib/13_corduroy.glsl`
- `textiles/lib/14_chainmail.glsl`
- `textiles/lib/15_sequins.glsl`

### thermal (10)
- `thermal/lib/01_pahoehoe_lava_crust_folding.glsl`
- `thermal/lib/02_steel_heat_tempering_oxide_band.glsl`
- `thermal/lib/03_lichtenberg_electrical_breakdown.glsl`
- `thermal/lib/04_laminar_to_turbulent_candle_flame.glsl`
- `thermal/lib/05_jacobs_ladder_plasma_arc.glsl`
- `thermal/lib/06_cooling_blackbody_ember_cracks.glsl`
- `thermal/lib/07_thermal_schlieren_mirage_plume.glsl`
- `thermal/lib/08_incandescent_coiled_tungsten_filament.glsl`
- `thermal/lib/09_welding_arc_and_molten_slag_pool.glsl`
- `thermal/lib/10_corona_discharge_on_high_voltage_tip.glsl`

### urban (10)
- `urban/lib/01_asphalt_aggregate_and_tar_crack.glsl`
- `urban/lib/02_board_formed_architectural_concrete.glsl`
- `urban/lib/03_retroreflective_road_paint_beads.glsl`
- `urban/lib/04_wet_asphalt_puddle_and_oil_slick.glsl`
- `urban/lib/05_flaking_lime_plaster_over_lath.glsl`
- `urban/lib/06_exposed_aggregate_sidewalk_slab.glsl`
- `urban/lib/07_tactile_paving_truncated_domes.glsl`
- `urban/lib/08_cast_iron_manhole_tread_pattern.glsl`
- `urban/lib/09_weathered_terracotta_stucco_wash.glsl`
- `urban/lib/10_expansion_joint_elastomeric_sealant.glsl`

### vfx_animated (10)
- `vfx_animated/lib/01_charge_and_release_energy_nova.glsl`
- `vfx_animated/lib/02_orbiting_elemental_trinity_rings.glsl`
- `vfx_animated/lib/03_propagating_flame_wave_corridor.glsl`
- `vfx_animated/lib/04_breathing_nebula_magic_sphere.glsl`
- `vfx_animated/lib/05_rapid_combo_slash_flurry.glsl`
- `vfx_animated/lib/06_rising_phoenix_wing_flare.glsl`
- `vfx_animated/lib/07_pulsing_emp_electromagnetic_grid.glsl`
- `vfx_animated/lib/08_spiraling_water_dragon_vortex.glsl`
- `vfx_animated/lib/09_morphing_liquid_mercury_singularity.glsl`
- `vfx_animated/lib/10_summoning_circle_ascension_pillar.glsl`

### vfx_palette (10)
- `vfx_palette/lib/01_arcane_slash_arc.glsl`
- `vfx_palette/lib/02_arcane_shield_hex_barrier.glsl`
- `vfx_palette/lib/03_arcane_blink_teleport_burst.glsl`
- `vfx_palette/lib/04_arcane_ground_slam_sigil.glsl`
- `vfx_palette/lib/05_arcane_homing_orb_trail.glsl`
- `vfx_palette/lib/06_arcane_channeling_beam.glsl`
- `vfx_palette/lib/07_arcane_buff_aura_vortex.glsl`
- `vfx_palette/lib/08_arcane_meteor_impact_dome.glsl`
- `vfx_palette/lib/09_arcane_chain_lightning_arc.glsl`
- `vfx_palette/lib/10_arcane_portal_rift_vortex.glsl`

### vfx_realistic (10)
- `vfx_realistic/lib/01_fuel_air_fireball_explosion.glsl`
- `vfx_realistic/lib/02_muzzle_flash_supersonic_blast.glsl`
- `vfx_realistic/lib/03_c4_shockwave_condensation_dome.glsl`
- `vfx_realistic/lib/04_napalm_ground_fire_wall.glsl`
- `vfx_realistic/lib/05_smoke_grenade_volumetric_plume.glsl`
- `vfx_realistic/lib/06_thermite_molten_spark_shower.glsl`
- `vfx_realistic/lib/07_artillery_dirt_geyser_impact.glsl`
- `vfx_realistic/lib/08_underwater_depth_charge_plume.glsl`
- `vfx_realistic/lib/09_jet_afterburner_mach_diamonds.glsl`
- `vfx_realistic/lib/10_phosphorus_airburst_tendrils.glsl`

### vfx_stylized (10)
- `vfx_stylized/lib/01_crimson_oni_blade_cleave.glsl`
- `vfx_stylized/lib/02_emerald_venom_acid_splash.glsl`
- `vfx_stylized/lib/03_solar_gold_holy_smite_pillar.glsl`
- `vfx_stylized/lib/04_violet_void_blackhole_pull.glsl`
- `vfx_stylized/lib/05_frost_teal_ice_nova_spikes.glsl`
- `vfx_stylized/lib/06_amber_earth_seismic_fissure.glsl`
- `vfx_stylized/lib/07_sakura_pink_healing_blossom.glsl`
- `vfx_stylized/lib/08_neon_magenta_plasma_grenade.glsl`
- `vfx_stylized/lib/09_jade_wind_tornado_ribbons.glsl`
- `vfx_stylized/lib/10_indigo_shadow_smoke_decoy.glsl`

### volumes (48)
- `volumes/checks/emission.glsl`
- `volumes/checks/experiments.glsl`
- `volumes/checks/slab.glsl`
- `volumes/examples/components.glsl`
- `volumes/examples/experiment_common.glsl`
- `volumes/examples/experiment_render.glsl`
- `volumes/examples/render.glsl`
- `volumes/lib/00_common.glsl`
- `volumes/lib/01_backlit_cumulus.glsl`
- `volumes/lib/02_self_shadowed_plume.glsl`
- `volumes/lib/03_moving_oculus.glsl`
- `volumes/lib/04_valley_inversion.glsl`
- `volumes/lib/05_vortex_ring.glsl`
- `volumes/lib/06_slatted_window.glsl`
- `volumes/lib/07_sweeping_searchlight.glsl`
- `volumes/lib/08_dust_devil.glsl`
- `volumes/lib/09_underwater_shimmer.glsl`
- `volumes/lib/10_eclipse_shadow.glsl`
- `volumes/lib/11_crossed_aerosol_beams.glsl`
- `volumes/lib/12_chromatic_extinction_cells.glsl`
- `volumes/lib/13_auroral_curtain.glsl`
- `volumes/lib/14_soot_flame.glsl`
- `volumes/lib/15_twilight_limb.glsl`
- `volumes/lib/16_laser_sheet_billows.glsl`
- `volumes/lib/17_embedded_lantern.glsl`
- `volumes/lib/18_mist_against_backdrop.glsl`
- `volumes/lib/19_shock_cells.glsl`
- `volumes/lib/20_second_scatter_cloud.glsl`
- `volumes/lib/21_dust_sheet_echo.glsl`
- `volumes/lib/22_two_deck_lidar.glsl`
- `volumes/lib/23_range_gated_fog.glsl`
- `volumes/lib/24_pulsating_dust_cavity.glsl`
- `volumes/lib/25_fluorescent_dye.glsl`
- `volumes/lib/26_bioluminescent_wake.glsl`
- `volumes/lib/27_diver_colour_chart.glsl`
- `volumes/lib/28_off_axis_strobe.glsl`
- `volumes/lib/29_cirrus_ice_halo.glsl`
- `volumes/lib/30_plate_crystal_sundogs.glsl`
- `volumes/lib/31_ice_plate_light_pillar.glsl`
- `volumes/lib/32_lunar_corona.glsl`
- `volumes/lib/33_aircraft_glory.glsl`
- `volumes/lib/34_fogbow_to_rainbow.glsl`
- `volumes/lib/35_polarized_skylight.glsl`
- `volumes/lib/36_milk_pencil_beam.glsl`
- `volumes/lib/37_marble_relief.glsl`
- `volumes/lib/38_nebula_pair.glsl`
- `volumes/lib/39_zodiacal_dust_disk.glsl`
- `volumes/lib/40_night_limb_airglow.glsl`

### wear (16)
- `wear/lib/01_directional_scuff_scratches.glsl`
- `wear/lib/02_contact_wear_on_handled_high_spots.glsl`
- `wear/lib/03_fretting_marks_around_a_joint.glsl`
- `wear/lib/04_pitting_corrosion.glsl`
- `wear/lib/05_copper_verdigris_runoff.glsl`
- `wear/lib/06_salt_efflorescence_on_masonry.glsl`
- `wear/lib/07_hard_water_rings.glsl`
- `wear/lib/08_greasy_fingerprint_ridges.glsl`
- `wear/lib/09_rain_cleaned_tracks_through_dust.glsl`
- `wear/lib/10_soot_spreading_above_a_vent.glsl`
- `wear/lib/11_lint_trapped_along_a_seam.glsl`
- `wear/lib/12_rust_spread.glsl`
- `wear/lib/13_lichen_growth.glsl`
- `wear/lib/14_melting.glsl`
- `wear/lib/15_charring_front.glsl`
- `wear/lib/16_water_staining.glsl`

