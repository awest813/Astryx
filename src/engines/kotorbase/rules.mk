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

# Base engine for KotOR games.

noinst_LTLIBRARIES += src/engines/kotorbase/libkotorbase.la
src_engines_kotorbase_libkotorbase_la_SOURCES =

src_engines_kotorbase_libkotorbase_la_SOURCES += \
    src/engines/kotorbase/types.h \
    src/engines/kotorbase/room.h \
    src/engines/kotorbase/object.h \
    src/engines/kotorbase/action.h \
    src/engines/kotorbase/item.h \
    src/engines/kotorbase/inventory.h \
    src/engines/kotorbase/creature.h \
    src/engines/kotorbase/situated.h \
    src/engines/kotorbase/placeable.h \
    src/engines/kotorbase/door.h \
    src/engines/kotorbase/module.h \
    src/engines/kotorbase/trigger.h \
    src/engines/kotorbase/triggeroccupancy.h \
    src/engines/kotorbase/trap.h \
    src/engines/kotorbase/heartbeatscheduler.h \
    src/engines/kotorbase/encounterrules.h \
    src/engines/kotorbase/encounter.h \
    src/engines/kotorbase/waypoint.h \
    src/engines/kotorbase/location.h \
    src/engines/kotorbase/sound.h \
    src/engines/kotorbase/area.h \
    src/engines/kotorbase/objectcontainer.h \
    src/engines/kotorbase/module.h \
    src/engines/kotorbase/partyconfig.h \
    src/engines/kotorbase/actionexecutor.h \
    src/engines/kotorbase/savedgame.h \
    src/engines/kotorbase/game.h \
    src/engines/kotorbase/partyleader.h \
    src/engines/kotorbase/partycontroller.h \
    src/engines/kotorbase/creaturesearch.h \
    src/engines/kotorbase/cameracontroller.h \
    src/engines/kotorbase/cinematicshot.h \
    src/engines/kotorbase/reputation.h \
    src/engines/kotorbase/levelup.h \
    src/engines/kotorbase/journal.h \
    src/engines/kotorbase/itemactions.h \
    src/engines/kotorbase/itemupgrades.h \
    src/engines/kotorbase/swoopminigame.h \
    src/engines/kotorbase/pazaak.h \
    src/engines/kotorbase/pazaakcollection.h \
    src/engines/kotorbase/pazaaktutorial.h \
    src/engines/kotorbase/creditssequence.h \
    src/engines/kotorbase/partyrevival.h \
    src/engines/kotorbase/deathsequence.h \
    src/engines/kotorbase/statussummary.h \
    src/engines/kotorbase/hudnotifications.h \
    src/engines/kotorbase/minigamedesc.h \
    src/engines/kotorbase/minigameruntime.h \
    src/engines/kotorbase/creatureinfo.h \
    src/engines/kotorbase/engine.h \
    src/engines/kotorbase/console.h \
    src/engines/kotorbase/actionqueue.h \
    src/engines/kotorbase/round.h \
    src/engines/kotorbase/creaturesounds.h \
    src/engines/kotorbase/visualeffects.h \
    src/engines/kotorbase/effect.h \
    src/engines/kotorbase/talent.h \
    src/engines/kotorbase/store.h \
    src/engines/kotorbase/actionmenu.h \
    src/engines/kotorbase/feedbackoptions.h \
    src/engines/kotorbase/itemusability.h \
    src/engines/kotorbase/pause.h \
    src/engines/kotorbase/perception.h \
    $(EMPTY)

src_engines_kotorbase_libkotorbase_la_SOURCES += \
    src/engines/kotorbase/room.cpp \
    src/engines/kotorbase/object.cpp \
    src/engines/kotorbase/action.cpp \
    src/engines/kotorbase/animationnames.cpp \
    src/engines/kotorbase/item.cpp \
    src/engines/kotorbase/inventory.cpp \
    src/engines/kotorbase/creature.cpp \
    src/engines/kotorbase/situated.cpp \
    src/engines/kotorbase/placeable.cpp \
    src/engines/kotorbase/door.cpp \
    src/engines/kotorbase/module.cpp \
    src/engines/kotorbase/trigger.cpp \
    src/engines/kotorbase/triggeroccupancy.cpp \
    src/engines/kotorbase/trap.cpp \
    src/engines/kotorbase/heartbeatscheduler.cpp \
    src/engines/kotorbase/encounterrules.cpp \
    src/engines/kotorbase/encounter.cpp \
    src/engines/kotorbase/waypoint.cpp \
    src/engines/kotorbase/location.cpp \
    src/engines/kotorbase/sound.cpp \
    src/engines/kotorbase/area.cpp \
    src/engines/kotorbase/objectcontainer.cpp \
    src/engines/kotorbase/module.cpp \
    src/engines/kotorbase/actionexecutor.cpp \
    src/engines/kotorbase/savedgame.cpp \
    src/engines/kotorbase/game.cpp \
    src/engines/kotorbase/partyleader.cpp \
    src/engines/kotorbase/partycontroller.cpp \
    src/engines/kotorbase/creaturesearch.cpp \
    src/engines/kotorbase/cameracontroller.cpp \
    src/engines/kotorbase/cinematicshot.cpp \
    src/engines/kotorbase/reputation.cpp \
    src/engines/kotorbase/levelup.cpp \
    src/engines/kotorbase/journal.cpp \
    src/engines/kotorbase/itemactions.cpp \
    src/engines/kotorbase/itemupgrades.cpp \
    src/engines/kotorbase/swoopminigame.cpp \
    src/engines/kotorbase/pazaak.cpp \
    src/engines/kotorbase/pazaakcollection.cpp \
    src/engines/kotorbase/pazaaktutorial.cpp \
    src/engines/kotorbase/creditssequence.cpp \
    src/engines/kotorbase/partyrevival.cpp \
    src/engines/kotorbase/deathsequence.cpp \
    src/engines/kotorbase/statussummary.cpp \
    src/engines/kotorbase/hudnotifications.cpp \
    src/engines/kotorbase/minigamedesc.cpp \
    src/engines/kotorbase/minigameruntime.cpp \
    src/engines/kotorbase/creatureinfo.cpp \
    src/engines/kotorbase/engine.cpp \
    src/engines/kotorbase/console.cpp \
    src/engines/kotorbase/actionqueue.cpp \
    src/engines/kotorbase/round.cpp \
    src/engines/kotorbase/creaturesounds.cpp \
    src/engines/kotorbase/visualeffects.cpp \
    src/engines/kotorbase/effect.cpp \
    src/engines/kotorbase/talent.cpp \
    src/engines/kotorbase/store.cpp \
    src/engines/kotorbase/actionmenu.cpp \
    src/engines/kotorbase/feedbackoptions.cpp \
    src/engines/kotorbase/itemusability.cpp \
    src/engines/kotorbase/pause.cpp \
    src/engines/kotorbase/perception.cpp \
    $(EMPTY)

include src/engines/kotorbase/script/rules.mk
include src/engines/kotorbase/gui/rules.mk
include src/engines/kotorbase/path/rules.mk
