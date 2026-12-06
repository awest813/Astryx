# xoreos - A reimplementation of BioWare's Aurora engine
#
# xoreos is the legal property of its developers, whose names
# can be found in the AUTHORS file distributed with this source
# distribution.
#
# xoreos is free software; you can redistribute it and/or
# modify it under the terms of the GNU General Public License
# as published by the Free Software Foundation; either version 3
# of the License, or (at your option) any later version.
#
# xoreos is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with xoreos. If not, see <http://www.gnu.org/licenses/>.

# Unit tests for the KotORBase namespace.

kotorbase_LIBS = \
    $(test_LIBS) \
    src/engines/kotorbase/libkotorbase.la \
    src/engines/libengines.la \
    src/events/libevents.la \
    src/video/libvideo.la \
    src/sound/libsound.la \
    src/graphics/libgraphics.la \
    src/aurora/libaurora.la \
    src/common/libcommon.la \
    tests/version/libversion.la \
    external/imgui/libimgui.la \
    $(LDADD)

check_PROGRAMS                                       += tests/engines/kotorbase/test_creatureinfo
tests_engines_kotorbase_test_creatureinfo_SOURCES     = tests/engines/kotorbase/creatureinfo.cpp
tests_engines_kotorbase_test_creatureinfo_LDADD       = $(kotorbase_LIBS)
tests_engines_kotorbase_test_creatureinfo_CXXFLAGS    = $(test_CXXFLAGS)

check_PROGRAMS                                       += tests/engines/kotorbase/test_encounter
tests_engines_kotorbase_test_encounter_SOURCES        = tests/engines/kotorbase/encounter.cpp
tests_engines_kotorbase_test_encounter_LDADD          = $(kotorbase_LIBS)
tests_engines_kotorbase_test_encounter_CXXFLAGS       = $(test_CXXFLAGS)

check_PROGRAMS                                       += tests/engines/kotorbase/test_combat
tests_engines_kotorbase_test_combat_SOURCES           = tests/engines/kotorbase/combat.cpp
tests_engines_kotorbase_test_combat_LDADD             = $(kotorbase_LIBS)
tests_engines_kotorbase_test_combat_CXXFLAGS          = $(test_CXXFLAGS)

check_PROGRAMS                                       += tests/engines/kotorbase/test_combat_ai
tests_engines_kotorbase_test_combat_ai_SOURCES        = tests/engines/kotorbase/combat_ai.cpp
tests_engines_kotorbase_test_combat_ai_LDADD          = $(kotorbase_LIBS)
tests_engines_kotorbase_test_combat_ai_CXXFLAGS       = $(test_CXXFLAGS)

check_PROGRAMS                                       += tests/engines/kotorbase/test_talent
tests_engines_kotorbase_test_talent_SOURCES           = tests/engines/kotorbase/talent.cpp
tests_engines_kotorbase_test_talent_LDADD             = $(kotorbase_LIBS)
tests_engines_kotorbase_test_talent_CXXFLAGS          = $(test_CXXFLAGS)

check_PROGRAMS                                       += tests/engines/kotorbase/test_interaction
tests_engines_kotorbase_test_interaction_SOURCES      = tests/engines/kotorbase/interaction.cpp
tests_engines_kotorbase_test_interaction_LDADD        = $(kotorbase_LIBS)
tests_engines_kotorbase_test_interaction_CXXFLAGS     = $(test_CXXFLAGS)

check_PROGRAMS                                       += tests/engines/kotorbase/test_effect_rules
tests_engines_kotorbase_test_effect_rules_SOURCES     = tests/engines/kotorbase/effect_rules.cpp
tests_engines_kotorbase_test_effect_rules_LDADD       = $(kotorbase_LIBS)
tests_engines_kotorbase_test_effect_rules_CXXFLAGS    = $(test_CXXFLAGS)

check_PROGRAMS                                       += tests/engines/kotorbase/test_inventory
tests_engines_kotorbase_test_inventory_SOURCES        = tests/engines/kotorbase/inventory.cpp
tests_engines_kotorbase_test_inventory_LDADD          = $(kotorbase_LIBS)
tests_engines_kotorbase_test_inventory_CXXFLAGS       = $(test_CXXFLAGS)

check_PROGRAMS                                       += tests/engines/kotorbase/test_save_serialization
tests_engines_kotorbase_test_save_serialization_SOURCES = tests/engines/kotorbase/save_serialization.cpp
tests_engines_kotorbase_test_save_serialization_LDADD   = $(kotorbase_LIBS)
tests_engines_kotorbase_test_save_serialization_CXXFLAGS = $(test_CXXFLAGS)

check_PROGRAMS                                       += tests/engines/kotorbase/test_item_property
tests_engines_kotorbase_test_item_property_SOURCES    = tests/engines/kotorbase/item_property.cpp
tests_engines_kotorbase_test_item_property_LDADD        = $(kotorbase_LIBS)
tests_engines_kotorbase_test_item_property_CXXFLAGS   = $(test_CXXFLAGS)

check_PROGRAMS                                       += tests/engines/kotorbase/test_effect
tests_engines_kotorbase_test_effect_SOURCES           = tests/engines/kotorbase/effect.cpp
tests_engines_kotorbase_test_effect_LDADD             = $(kotorbase_LIBS)
tests_engines_kotorbase_test_effect_CXXFLAGS          = $(test_CXXFLAGS)

check_PROGRAMS                                           += tests/engines/kotorbase/test_nwscript_functions
tests_engines_kotorbase_test_nwscript_functions_SOURCES   = tests/engines/kotorbase/nwscript_functions.cpp
tests_engines_kotorbase_test_nwscript_functions_LDADD     = $(kotorbase_LIBS)
tests_engines_kotorbase_test_nwscript_functions_CXXFLAGS  = $(test_CXXFLAGS)

check_PROGRAMS                                           += tests/engines/kotorbase/test_alignment_xp
tests_engines_kotorbase_test_alignment_xp_SOURCES         = tests/engines/kotorbase/alignment_xp.cpp
tests_engines_kotorbase_test_alignment_xp_LDADD           = $(kotorbase_LIBS)
tests_engines_kotorbase_test_alignment_xp_CXXFLAGS        = $(test_CXXFLAGS)

check_PROGRAMS                                           += tests/engines/kotorbase/test_endar_spire_golden
tests_engines_kotorbase_test_endar_spire_golden_SOURCES   = tests/engines/kotorbase/endar_spire_golden.cpp
tests_engines_kotorbase_test_endar_spire_golden_LDADD     = $(kotorbase_LIBS)
tests_engines_kotorbase_test_endar_spire_golden_CXXFLAGS  = $(test_CXXFLAGS)

check_PROGRAMS                                            += tests/engines/kotorbase/test_endar_spire_effects
tests_engines_kotorbase_test_endar_spire_effects_SOURCES   = tests/engines/kotorbase/endar_spire_effects.cpp
tests_engines_kotorbase_test_endar_spire_effects_LDADD     = $(kotorbase_LIBS)
tests_engines_kotorbase_test_endar_spire_effects_CXXFLAGS  = $(test_CXXFLAGS)

check_PROGRAMS                                           += tests/engines/kotorbase/test_levelup
tests_engines_kotorbase_test_levelup_SOURCES                = tests/engines/kotorbase/levelup.cpp
tests_engines_kotorbase_test_levelup_LDADD                  = $(kotorbase_LIBS)
tests_engines_kotorbase_test_levelup_CXXFLAGS               = $(test_CXXFLAGS)

check_PROGRAMS                                              += tests/engines/kotorbase/test_swoopminigame
tests_engines_kotorbase_test_swoopminigame_SOURCES          = tests/engines/kotorbase/swoopminigame.cpp
tests_engines_kotorbase_test_swoopminigame_LDADD            = $(kotorbase_LIBS)
tests_engines_kotorbase_test_swoopminigame_CXXFLAGS         = $(test_CXXFLAGS)

check_PROGRAMS                                           += tests/engines/kotorbase/test_camera_cutscene
tests_engines_kotorbase_test_camera_cutscene_SOURCES        = tests/engines/kotorbase/camera_cutscene.cpp
tests_engines_kotorbase_test_camera_cutscene_LDADD          = $(kotorbase_LIBS)
tests_engines_kotorbase_test_camera_cutscene_CXXFLAGS       = $(test_CXXFLAGS)

check_PROGRAMS                                           += tests/engines/kotorbase/test_taris_progression
tests_engines_kotorbase_test_taris_progression_SOURCES    = tests/engines/kotorbase/taris_progression.cpp
tests_engines_kotorbase_test_taris_progression_LDADD      = $(kotorbase_LIBS)
tests_engines_kotorbase_test_taris_progression_CXXFLAGS   = $(test_CXXFLAGS)

check_PROGRAMS                                           += tests/engines/kotorbase/test_taris_upper_city
tests_engines_kotorbase_test_taris_upper_city_SOURCES     = tests/engines/kotorbase/taris_upper_city.cpp
tests_engines_kotorbase_test_taris_upper_city_LDADD       = $(kotorbase_LIBS)
tests_engines_kotorbase_test_taris_upper_city_CXXFLAGS    = $(test_CXXFLAGS)

check_PROGRAMS                                              += tests/engines/kotorbase/test_cinematic_scripting
tests_engines_kotorbase_test_cinematic_scripting_SOURCES    = tests/engines/kotorbase/cinematic_scripting.cpp
tests_engines_kotorbase_test_cinematic_scripting_LDADD      = $(kotorbase_LIBS)
tests_engines_kotorbase_test_cinematic_scripting_CXXFLAGS   = $(test_CXXFLAGS)

check_PROGRAMS                                                 += tests/engines/kotorbase/test_dantooine_progression
tests_engines_kotorbase_test_dantooine_progression_SOURCES     = tests/engines/kotorbase/dantooine_progression.cpp
tests_engines_kotorbase_test_dantooine_progression_LDADD       = $(kotorbase_LIBS)
tests_engines_kotorbase_test_dantooine_progression_CXXFLAGS    = $(test_CXXFLAGS)

check_PROGRAMS                                                 += tests/engines/kotorbase/test_dantooine_cinematic
tests_engines_kotorbase_test_dantooine_cinematic_SOURCES       = tests/engines/kotorbase/dantooine_cinematic.cpp
tests_engines_kotorbase_test_dantooine_cinematic_LDADD         = $(kotorbase_LIBS)
tests_engines_kotorbase_test_dantooine_cinematic_CXXFLAGS      = $(test_CXXFLAGS)

check_PROGRAMS                                                 += tests/engines/kotorbase/test_parity_p0_natives
tests_engines_kotorbase_test_parity_p0_natives_SOURCES         = tests/engines/kotorbase/parity_p0_natives.cpp
tests_engines_kotorbase_test_parity_p0_natives_LDADD           = $(kotorbase_LIBS)
tests_engines_kotorbase_test_parity_p0_natives_CXXFLAGS        = $(test_CXXFLAGS)

check_PROGRAMS                                                 += tests/engines/kotorbase/test_flanking
tests_engines_kotorbase_test_flanking_SOURCES                  = tests/engines/kotorbase/flanking.cpp
tests_engines_kotorbase_test_flanking_LDADD                    = $(kotorbase_LIBS)
tests_engines_kotorbase_test_flanking_CXXFLAGS                 = $(test_CXXFLAGS)

check_PROGRAMS                                                 += tests/engines/kotorbase/test_lineofsight
tests_engines_kotorbase_test_lineofsight_SOURCES               = tests/engines/kotorbase/lineofsight.cpp
tests_engines_kotorbase_test_lineofsight_LDADD                 = $(kotorbase_LIBS)
tests_engines_kotorbase_test_lineofsight_CXXFLAGS              = $(test_CXXFLAGS)

check_PROGRAMS                                                 += tests/engines/kotorbase/test_nwscript_natives
tests_engines_kotorbase_test_nwscript_natives_SOURCES          = tests/engines/kotorbase/nwscript_natives.cpp
tests_engines_kotorbase_test_nwscript_natives_LDADD            = $(kotorbase_LIBS)
tests_engines_kotorbase_test_nwscript_natives_CXXFLAGS         = $(test_CXXFLAGS)

check_PROGRAMS                                                 += tests/engines/kotorbase/test_cinematic_camera
tests_engines_kotorbase_test_cinematic_camera_SOURCES          = tests/engines/kotorbase/cinematic_camera.cpp
tests_engines_kotorbase_test_cinematic_camera_LDADD            = $(kotorbase_LIBS)
tests_engines_kotorbase_test_cinematic_camera_CXXFLAGS         = $(test_CXXFLAGS)

check_PROGRAMS                                           += tests/engines/kotorbase/test_pathfollow
tests_engines_kotorbase_test_pathfollow_SOURCES           = tests/engines/kotorbase/pathfollow.cpp
tests_engines_kotorbase_test_pathfollow_LDADD             = $(kotorbase_LIBS)
tests_engines_kotorbase_test_pathfollow_CXXFLAGS          = $(test_CXXFLAGS)

check_PROGRAMS                                           += tests/engines/kotorbase/test_actionmenu
tests_engines_kotorbase_test_actionmenu_SOURCES           = tests/engines/kotorbase/actionmenu.cpp
tests_engines_kotorbase_test_actionmenu_LDADD             = $(kotorbase_LIBS)
tests_engines_kotorbase_test_actionmenu_CXXFLAGS          = $(test_CXXFLAGS)

check_PROGRAMS                                           += tests/engines/kotorbase/test_pause
tests_engines_kotorbase_test_pause_SOURCES                = tests/engines/kotorbase/pause.cpp
tests_engines_kotorbase_test_pause_LDADD                  = $(kotorbase_LIBS)
tests_engines_kotorbase_test_pause_CXXFLAGS               = $(test_CXXFLAGS)

check_PROGRAMS                                           += tests/engines/kotorbase/test_worldscript
tests_engines_kotorbase_test_worldscript_SOURCES          = tests/engines/kotorbase/worldscript.cpp
tests_engines_kotorbase_test_worldscript_LDADD            = $(kotorbase_LIBS)
tests_engines_kotorbase_test_worldscript_CXXFLAGS         = $(test_CXXFLAGS)

check_PROGRAMS                                           += tests/engines/kotorbase/test_animationevents
tests_engines_kotorbase_test_animationevents_SOURCES      = tests/engines/kotorbase/animationevents.cpp
tests_engines_kotorbase_test_animationevents_LDADD        = $(kotorbase_LIBS)
tests_engines_kotorbase_test_animationevents_CXXFLAGS     = $(test_CXXFLAGS)

check_PROGRAMS                                           += tests/engines/kotorbase/test_creaturesounds
tests_engines_kotorbase_test_creaturesounds_SOURCES       = tests/engines/kotorbase/creaturesounds.cpp
tests_engines_kotorbase_test_creaturesounds_LDADD         = $(kotorbase_LIBS)
tests_engines_kotorbase_test_creaturesounds_CXXFLAGS      = $(test_CXXFLAGS)

check_PROGRAMS                                           += tests/engines/kotorbase/test_endar_spire_flow
tests_engines_kotorbase_test_endar_spire_flow_SOURCES     = tests/engines/kotorbase/endar_spire_flow.cpp
tests_engines_kotorbase_test_endar_spire_flow_LDADD       = $(kotorbase_LIBS)
tests_engines_kotorbase_test_endar_spire_flow_CXXFLAGS    = $(test_CXXFLAGS)

check_PROGRAMS                                           += tests/engines/kotorbase/test_k1_script_natives
tests_engines_kotorbase_test_k1_script_natives_SOURCES    = tests/engines/kotorbase/k1_script_natives.cpp
tests_engines_kotorbase_test_k1_script_natives_LDADD      = $(kotorbase_LIBS)
tests_engines_kotorbase_test_k1_script_natives_CXXFLAGS   = $(test_CXXFLAGS)

check_PROGRAMS                                       += tests/engines/kotorbase/test_pazaak
tests_engines_kotorbase_test_pazaak_SOURCES           = tests/engines/kotorbase/pazaak.cpp
tests_engines_kotorbase_test_pazaak_LDADD             = $(kotorbase_LIBS)
tests_engines_kotorbase_test_pazaak_CXXFLAGS          = $(test_CXXFLAGS)

check_PROGRAMS                                       += tests/engines/kotorbase/test_creditssequence
tests_engines_kotorbase_test_creditssequence_SOURCES  = tests/engines/kotorbase/creditssequence.cpp
tests_engines_kotorbase_test_creditssequence_LDADD    = $(kotorbase_LIBS)
tests_engines_kotorbase_test_creditssequence_CXXFLAGS = $(test_CXXFLAGS)

check_PROGRAMS                                       += tests/engines/kotorbase/test_partyrevival
tests_engines_kotorbase_test_partyrevival_SOURCES     = tests/engines/kotorbase/partyrevival.cpp
tests_engines_kotorbase_test_partyrevival_LDADD       = $(kotorbase_LIBS)
tests_engines_kotorbase_test_partyrevival_CXXFLAGS    = $(test_CXXFLAGS)

check_PROGRAMS                                       += tests/engines/kotorbase/test_statussummary
tests_engines_kotorbase_test_statussummary_SOURCES    = tests/engines/kotorbase/statussummary.cpp
tests_engines_kotorbase_test_statussummary_LDADD      = $(kotorbase_LIBS)
tests_engines_kotorbase_test_statussummary_CXXFLAGS   = $(test_CXXFLAGS)

check_PROGRAMS                                       += tests/engines/kotorbase/test_journal
tests_engines_kotorbase_test_journal_SOURCES          = tests/engines/kotorbase/journal.cpp
tests_engines_kotorbase_test_journal_LDADD            = $(kotorbase_LIBS)
tests_engines_kotorbase_test_journal_CXXFLAGS         = $(test_CXXFLAGS)

check_PROGRAMS                                       += tests/engines/kotorbase/test_deathsequence
tests_engines_kotorbase_test_deathsequence_SOURCES    = tests/engines/kotorbase/deathsequence.cpp
tests_engines_kotorbase_test_deathsequence_LDADD      = $(kotorbase_LIBS)
tests_engines_kotorbase_test_deathsequence_CXXFLAGS   = $(test_CXXFLAGS)

check_PROGRAMS                                       += tests/engines/kotorbase/test_pazaakcollection
tests_engines_kotorbase_test_pazaakcollection_SOURCES = tests/engines/kotorbase/pazaakcollection.cpp
tests_engines_kotorbase_test_pazaakcollection_LDADD   = $(kotorbase_LIBS)
tests_engines_kotorbase_test_pazaakcollection_CXXFLAGS = $(test_CXXFLAGS)

check_PROGRAMS                                       += tests/engines/kotorbase/test_hudnotifications
tests_engines_kotorbase_test_hudnotifications_SOURCES = tests/engines/kotorbase/hudnotifications.cpp
tests_engines_kotorbase_test_hudnotifications_LDADD   = $(kotorbase_LIBS)
tests_engines_kotorbase_test_hudnotifications_CXXFLAGS = $(test_CXXFLAGS)

check_PROGRAMS += tests/engines/kotorbase/test_pazaaktutorial
tests_engines_kotorbase_test_pazaaktutorial_SOURCES = tests/engines/kotorbase/pazaaktutorial.cpp
tests_engines_kotorbase_test_pazaaktutorial_LDADD = $(kotorbase_LIBS)
tests_engines_kotorbase_test_pazaaktutorial_CXXFLAGS = $(test_CXXFLAGS)

check_PROGRAMS += tests/engines/kotorbase/test_feedbackoptions
tests_engines_kotorbase_test_feedbackoptions_SOURCES = tests/engines/kotorbase/feedbackoptions.cpp
tests_engines_kotorbase_test_feedbackoptions_LDADD = $(kotorbase_LIBS)
tests_engines_kotorbase_test_feedbackoptions_CXXFLAGS = $(test_CXXFLAGS)

check_PROGRAMS += tests/engines/kotorbase/test_checkboxitem
tests_engines_kotorbase_test_checkboxitem_SOURCES = tests/engines/kotorbase/checkboxitem.cpp
tests_engines_kotorbase_test_checkboxitem_LDADD = $(kotorbase_LIBS)
tests_engines_kotorbase_test_checkboxitem_CXXFLAGS = $(test_CXXFLAGS)

check_PROGRAMS += tests/engines/kotorbase/test_itemusability
tests_engines_kotorbase_test_itemusability_SOURCES = tests/engines/kotorbase/itemusability.cpp
tests_engines_kotorbase_test_itemusability_LDADD = $(kotorbase_LIBS)
tests_engines_kotorbase_test_itemusability_CXXFLAGS = $(test_CXXFLAGS)
