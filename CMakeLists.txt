cmake_minimum_required(VERSION 3.25)

# Release is what servers run. ReleaseWithDebug is the same without optimisation, which makes stepping through the code possible.
set(CMAKE_CONFIGURATION_TYPES Release ReleaseWithDebug)

# The libraries in vcpkg.json. vcpkg itself is found through VCPKG_ROOT, or else through "vcpkg integrate install".
if(NOT DEFINED CMAKE_TOOLCHAIN_FILE)
	set(vcpkg_root "$ENV{VCPKG_ROOT}")
	if(NOT vcpkg_root AND EXISTS "$ENV{LOCALAPPDATA}/vcpkg/vcpkg.path.txt")
		file(STRINGS "$ENV{LOCALAPPDATA}/vcpkg/vcpkg.path.txt" vcpkg_root LIMIT_COUNT 1)
	endif()
	cmake_path(SET CMAKE_TOOLCHAIN_FILE NORMALIZE "${vcpkg_root}/scripts/buildsystems/vcpkg.cmake")
	if(NOT EXISTS "${CMAKE_TOOLCHAIN_FILE}")
		message(FATAL_ERROR "Could not find vcpkg. Install it, then run \"vcpkg integrate install\" or set VCPKG_ROOT to its folder.")
	endif()
	set(CMAKE_TOOLCHAIN_FILE "${CMAKE_TOOLCHAIN_FILE}" CACHE FILEPATH "")
endif()
set(VCPKG_TARGET_TRIPLET x86-windows-static-md CACHE STRING "")
set(VCPKG_APPLOCAL_DEPS OFF CACHE BOOL "")
set(CMAKE_MAP_IMPORTED_CONFIG_RELEASEWITHDEBUG Release)

# The version is the one of the first section in the changelog. After a change there, "cmake --preset default" is necessary.
file(STRINGS CHANGELOG.md version REGEX "^## " LIMIT_COUNT 1)
string(SUBSTRING "${version}" 3 -1 version)
if(NOT version MATCHES "^(20[0-9][0-9])R([1-9][0-9]*)(-rc[1-9][0-9]*)?$")
	message(FATAL_ERROR "\"${version}\" in CHANGELOG.md is not a version. It has to be the year and the number of the release in this year, for example 2027R1. A release candidate is 2027R1-rc1.")
endif()

# CMake and Windows only know versions with numbers, so 2027R1 and its candidates are 2027.1 for them.
project(FLHook VERSION ${CMAKE_MATCH_1}.${CMAKE_MATCH_2} LANGUAGES CXX)

if(NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
	message(FATAL_ERROR "Freelancer is a 32-bit program, so FLHook has to be built with the 32-bit MSVC compiler. Use \"cmake --preset default\".")
endif()

find_package(magic_enum CONFIG REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)
find_package(spdlog CONFIG REQUIRED)
find_package(SQLiteCpp CONFIG REQUIRED)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

# These replace CMake's own defaults, which also turn off assert() by defining NDEBUG.
set(CMAKE_CXX_FLAGS_RELEASE "/O2")
set(CMAKE_CXX_FLAGS_RELEASEWITHDEBUG "/Od")
# Debug information goes into the object files first, so that targets can share a precompiled header. The linker still creates one .pdb for each DLL.
set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT Embedded)

# 4251: a class for plugins has members that are not exported. That only matters if plugins are built with another compiler or other settings than FLHook.
# 4714: the compiler decided not to inline a function of result.hpp.
add_compile_options(/W4 /permissive- /utf-8 /MP /wd4251 /wd4714)
# /DEBUG would keep code that nobody uses, and with it functions of Windows that older versions of Wine do not have.
add_link_options(/DEBUG /INCREMENTAL:NO /OPT:REF)

set_property(GLOBAL PROPERTY USE_FOLDERS ON)
set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT FLHook)

# The dist folder has the same layout as the EXE folder of a server.
set(dist "${CMAKE_SOURCE_DIR}/dist/$<CONFIG>")

# Copies a DLL or program to the server that FLHOOK_COPY_PATH or FL_PATH points to, if any, after each build.
function(copy_to_server target folder)
	add_custom_command(TARGET ${target} POST_BUILD VERBATIM
		COMMAND "${CMAKE_COMMAND}" "-DFILE=$<TARGET_FILE:${target}>" "-DPDB=$<TARGET_PDB_FILE:${target}>" "-DFOLDER=${folder}" -DCONFIG=$<CONFIG>
			-P "${CMAKE_SOURCE_DIR}/cmake/CopyToServer.cmake")
endfunction()

# Lets Windows and the installer know the version of a DLL or program.
function(add_version target description)
	configure_file(cmake/Version.rc.in "${PROJECT_BINARY_DIR}/${target}.rc" @ONLY)
	target_sources(${target} PRIVATE "${PROJECT_BINARY_DIR}/${target}.rc")
endfunction()

# FLHook.dll

file(GLOB_RECURSE public_headers CONFIGURE_DEPENDS include/FLHook.hpp include/FLHook/*.hpp)
file(GLOB_RECURSE other_headers CONFIGURE_DEPENDS external/FLCore/*.h source/*.hpp)
add_library(FLHook SHARED
	${other_headers}
	source/Admin/AdminConsole.cpp
	source/Admin/AdminSocket.cpp
	source/Admin/Blowfish.cpp
	source/Admin/CCmds.cpp
	source/Admin/CInGame.cpp
	source/Commands/Admin/Characters.cpp
	source/Commands/Admin/Messages.cpp
	source/Commands/Admin/Moderation.cpp
	source/Commands/Admin/Movement.cpp
	source/Commands/Admin/Players.cpp
	source/Commands/Admin/Plugins.cpp
	source/Commands/Admin/Server.cpp
	source/Commands/AdminCommands.cpp
	source/Commands/Arguments.cpp
	source/Commands/Commands.cpp
	source/Commands/Player/Help.cpp
	source/Commands/Player/Ignore.cpp
	source/Commands/Player/Mail.cpp
	source/Commands/Player/Players.cpp
	source/Commands/Player/Server.cpp
	source/Commands/Player/Settings.cpp
	source/Commands/PlayerCommands.cpp
	source/Data/Bases.cpp
	source/Data/CharacterFile.cpp
	source/Data/GameLists.cpp
	source/Data/Lights.cpp
	source/Data/PilotPersonalities.cpp
	source/Data/Strings.cpp
	source/Data/ZoneUtilities.cpp
	source/Diagnostics/Console.cpp
	source/Diagnostics/Exceptions.cpp
	source/Diagnostics/HashLog.cpp
	source/Diagnostics/Logging.cpp
	source/Diagnostics/PerformanceTimer.cpp
	source/Features/AddressBans.cpp
	source/Features/ClientInfo.cpp
	source/Features/DeathMessages.cpp
	source/Features/Heartbeat.cpp
	source/Features/ListServers.cpp
	source/Features/Mail.cpp
	source/Features/OfflineChanges.cpp
	source/Features/PlayerDamage.cpp
	source/Features/PluginManager.cpp
	source/Features/ShutdownTimer.cpp
	source/Features/StartupCache.cpp
	source/Features/TempBan.cpp
	source/Features/Timers.cpp
	source/Fixes/CharacterList.cpp
	source/Fixes/Clock.cpp
	source/Fixes/ContentCrashes.cpp
	source/Fixes/CrashLog.cpp
	source/Fixes/Engines.cpp
	source/Fixes/JumpGates.cpp
	source/Fixes/Missions.cpp
	source/Fixes/ModelCrashes.cpp
	source/Fixes/Reputation.cpp
	source/Fixes/Shields.cpp
	source/Fixes/ShipPurchase.cpp
	source/FLHook.cpp
	source/Helpers/Accounts.cpp
	source/Helpers/Admin.cpp
	source/Helpers/Client.cpp
	source/Helpers/Error.cpp
	source/Helpers/Files.cpp
	source/Helpers/Flcodec.cpp
	source/Helpers/FLPacket.cpp
	source/Helpers/Game.cpp
	source/Helpers/Ini.cpp
	source/Helpers/Math.cpp
	source/Helpers/Message.cpp
	source/Helpers/Npcs.cpp
	source/Helpers/Player/Cash.cpp
	source/Helpers/Player/CharacterEditor.cpp
	source/Helpers/Player/CharacterFile.cpp
	source/Helpers/Player/Characters.cpp
	source/Helpers/Player/Equipment.cpp
	source/Helpers/Player/Group.cpp
	source/Helpers/Player/Moderation.cpp
	source/Helpers/Player/Position.cpp
	source/Helpers/Player/Reputation.cpp
	source/Helpers/Player/Ship.cpp
	source/Helpers/Player/ShipEquipment.cpp
	source/Helpers/Player/Statistics.cpp
	source/Helpers/Solar.cpp
	source/Helpers/Time.cpp
	source/Hooks/Client/ClientInterface.cpp
	source/Hooks/Engine/CharacterFile.cpp
	source/Hooks/Engine/Damage.cpp
	source/Hooks/Engine/Death.cpp
	source/Hooks/Engine/Disconnect.cpp
	source/Hooks/Engine/Docking.cpp
	source/Hooks/Engine/SaveFolder.cpp
	source/Hooks/Engine/SendChat.cpp
	source/Hooks/Engine/SendComm.cpp
	source/Hooks/Engine/Ship.cpp
	source/Hooks/Engine/Time.cpp
	source/Hooks/Install.cpp
	source/Hooks/PatchList.cpp
	source/Hooks/Server/Character.cpp
	source/Hooks/Server/Chat.cpp
	source/Hooks/Server/Connection.cpp
	source/Hooks/Server/Docking.cpp
	source/Hooks/Server/Flight.cpp
	source/Hooks/Server/Server.cpp
	source/Hooks/Server/ServerInterface.cpp
	source/Hooks/Server/Trade.cpp
	source/Settings.cpp
	source/Window/ActionsPage.cpp
	source/Window/CharacterReader.cpp
	source/Window/CharactersPage.cpp
	source/Window/CharacterTabs.cpp
	source/Window/CharacterWindow.cpp
	source/Window/ChatPage.cpp
	source/Window/CommandForm.cpp
	source/Window/CommandsPage.cpp
	source/Window/Controls.cpp
	source/Window/Field.cpp
	source/Window/ItemsEditor.cpp
	source/Window/Picker.cpp
	source/Window/PlayersPage.cpp
	source/Window/PluginsPage.cpp
	source/Window/Popup.cpp
	source/Window/ServerPage.cpp
	source/Window/SettingsForm.cpp
	source/Window/SettingsPage.cpp
	source/Window/SettingValues.cpp
	source/Window/Snapshot.cpp
	source/Window/ValueEditor.cpp
	source/Window/Window.cpp
	source/Window/Window.rc)
source_group(TREE "${CMAKE_SOURCE_DIR}" FILES ${public_headers} ${other_headers})

# Every header for plugins has to work on its own. The target FLHook_verify_interface_header_sets checks this, it compiles each of them separately.
target_sources(FLHook PUBLIC FILE_SET HEADERS BASE_DIRS include FILES ${public_headers})
set_target_properties(FLHook PROPERTIES VERIFY_INTERFACE_HEADER_SETS ON)

# SYSTEM turns off warnings about headers that are not ours, which includes those of the game.
target_include_directories(FLHook SYSTEM PUBLIC external external/FLCore)
target_include_directories(FLHook PUBLIC include PRIVATE source)
target_compile_definitions(FLHook PUBLIC SERVER NOMINMAX _CRT_SECURE_NO_WARNINGS _WINSOCK_DEPRECATED_NO_WARNINGS PRIVATE FLHOOK)
set_source_files_properties(source/FLHook.cpp PROPERTIES COMPILE_DEFINITIONS FLHOOK_VERSION="${version}")
target_precompile_headers(FLHook PRIVATE source/Global.hpp)
target_link_directories(FLHook PUBLIC external/FLCore)
target_link_libraries(FLHook
	PUBLIC
		FLCoreCommon FLCoreDACom FLCoreDALib FLCoreFLServerEXE FLCoreRemoteClient FLCoreServer
		magic_enum::magic_enum nlohmann_json::nlohmann_json spdlog::spdlog SQLiteCpp
	PRIVATE ws2_32 user32 gdi32)

# /EHa lets catch (...) also catch access violations, which FLHook relies on to survive crashes in FLServer.
target_compile_options(FLHook PRIVATE /EHa /Oi $<$<CONFIG:Release>:/GL>)
target_link_options(FLHook PRIVATE $<$<CONFIG:Release>:/LTCG> /OPT:ICF /DYNAMICBASE:NO /NXCOMPAT:NO)
set_target_properties(FLHook PROPERTIES
	RUNTIME_OUTPUT_DIRECTORY "${dist}"
	PDB_OUTPUT_DIRECTORY "${dist}")
add_version(FLHook "FLHook: HD Edition")
copy_to_server(FLHook .)

# Plugins. Each folder in this list becomes plugins/<folder>.dll, made of all the .cpp files in it.

set(plugins
	afk
	anti_jump_disconnect
	arena
	autobuy
	bank
	betting
	bounty_hunt
	cargo_drop
	carrier
	character_restarts
	chat
	cloak
	community_goals
	connection_monitor
	crafting
	daily_tasks
	death_penalty
	depot
	discord
	docking_rules
	friend_or_foe
	hangar
	hull_regeneration
	insurance
	ip_ban
	jump_drive
	kill_tracker
	login_sound
	loot_tables
	mark
	mining_control
	misc_commands
	missions
	npc_control
	purchase_restrictions
	rename
	repair_guns
	reputation_rules
	ship_customization
	solar_control
	spin_protection
	startup_solars
	status_file
	story_missions
	system_sensor
	tax
	wardrobe
	wave_defence)

# The template is only there to be copied. It is compiled too, so that it keeps working, but it does not end up in dist.
# The files *Tests.cpp are not part of a plugin, but of the program that tests all of them.
foreach(plugin IN LISTS plugins ITEMS _plugin_template)
	file(GLOB sources CONFIGURE_DEPENDS plugins/${plugin}/*.cpp plugins/${plugin}/*.hpp)
	list(FILTER sources EXCLUDE REGEX "Tests\\.cpp$")
	file(GLOB tests_of_plugin CONFIGURE_DEPENDS plugins/${plugin}/*Tests.cpp)
	list(APPEND plugin_tests ${tests_of_plugin})
	add_library(${plugin} MODULE ${sources})
	target_link_libraries(${plugin} PRIVATE FLHook)
	set_target_properties(${plugin} PROPERTIES FOLDER Plugins DEFINE_SYMBOL "")
endforeach()

# FLHook.hpp takes most of the time that a plugin needs to compile. It is compiled once, together with the template, and all plugins use the result.
target_precompile_headers(_plugin_template PRIVATE include/FLHook.hpp)
foreach(plugin IN LISTS plugins)
	target_precompile_headers(${plugin} REUSE_FROM _plugin_template)
endforeach()

set_source_files_properties(plugins/discord/Internet.cpp PROPERTIES COMPILE_DEFINITIONS FLHOOK_VERSION_NUMBER="${PROJECT_VERSION}")

foreach(plugin IN LISTS plugins)
	set_target_properties(${plugin} PROPERTIES
		LIBRARY_OUTPUT_DIRECTORY "${dist}/plugins"
		PDB_OUTPUT_DIRECTORY "${dist}/plugins")
	copy_to_server(${plugin} plugins)
endforeach()

# The characters that players can choose with Character Restarts. They are not copied to a server, because its admin could have changed them.
add_custom_target(restarts VERBATIM
	COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different "${CMAKE_SOURCE_DIR}/plugins/character_restarts/restarts" "${dist}/config/restarts")
set_target_properties(restarts PROPERTIES FOLDER Plugins)
add_dependencies(character_restarts restarts)

# FLWatcher.exe starts the server, and again if it crashes or hangs. It contains the C++ runtime, so that it runs everywhere.

add_executable(FLWatcher watcher/Main.cpp watcher/Watcher.cpp watcher/Watcher.hpp)
target_include_directories(FLWatcher PRIVATE source)
target_compile_definitions(FLWatcher PRIVATE NOMINMAX)
target_link_libraries(FLWatcher PRIVATE shlwapi)
set_target_properties(FLWatcher PROPERTIES
	MSVC_RUNTIME_LIBRARY MultiThreaded
	RUNTIME_OUTPUT_DIRECTORY "${dist}"
	PDB_OUTPUT_DIRECTORY "${dist}")
add_version(FLWatcher "Starts the server of Freelancer, and again if it crashes or hangs")
copy_to_server(FLWatcher .)

# The installer. It contains everything from above, and the Visual C++ Redistributable of the compiler that was used.

set(x86 "ProgramFiles(x86)") # the name of the variable can't be written directly
find_program(ISCC iscc PATHS "$ENV{ProgramFiles}/Inno Setup 7" "$ENV{${x86}}/Inno Setup 7" "$ENV{${x86}}/Inno Setup 6"
	"$ENV{LOCALAPPDATA}/Programs/Inno Setup 7" "$ENV{LOCALAPPDATA}/Programs/Inno Setup 6")
string(REGEX REPLACE "/Tools/MSVC/.*" "/Redist/MSVC/${CMAKE_VS_PLATFORM_TOOLSET}/vc_redist.x86.exe" redistributable "${CMAKE_CXX_COMPILER}")
if(ISCC)
	add_custom_target(installer VERBATIM
		COMMAND "${ISCC}" /Qp "/DRedistributable=${redistributable}" "${CMAKE_SOURCE_DIR}/installer/FLHook.iss")
else()
	add_custom_target(installer VERBATIM
		COMMAND "${CMAKE_COMMAND}" -E echo "Install Inno Setup, then run \"cmake --preset default\" again."
		COMMAND "${CMAKE_COMMAND}" -E false)
endif()
add_dependencies(installer FLHook FLWatcher ${plugins})
set_target_properties(installer PROPERTIES FOLDER Installer)

# Tests. This is FLHook as a program, which uses the real DLLs of the game in tests/game. See "Running the Tests" in docs/CONTRIBUTING.md.

find_package(doctest CONFIG REQUIRED)
set(tests_folder "${PROJECT_BINARY_DIR}/tests/$<CONFIG>") # like the folder of the game, with EXE and DATA
enable_testing()

file(GLOB tests CONFIGURE_DEPENDS tests/*.cpp tests/*.hpp)
add_executable(tests EXCLUDE_FROM_ALL ${tests} ${plugin_tests} watcher/Watcher.cpp watcher/WatcherTests.cpp $<TARGET_OBJECTS:FLHook>)
target_include_directories(tests PRIVATE source tests watcher)
target_compile_definitions(tests PRIVATE FLHOOK DOCS_FOLDER="${PROJECT_SOURCE_DIR}/docs")
target_compile_options(tests PRIVATE /EHa)
target_link_directories(tests PUBLIC external/FLCore)
target_link_libraries(tests PUBLIC FLCoreCommon FLCoreDACom FLCoreDALib FLCoreFLServerEXE FLCoreRemoteClient FLCoreServer spdlog::spdlog SQLiteCpp
	PRIVATE $<COMPILE_ONLY:FLHook> doctest::doctest ws2_32 user32 gdi32 delayimp)
# The DLLs of the game and FLServer.exe can only be loaded at their own addresses, so this program has to be somewhere else.
target_link_options(tests PRIVATE /DELAYLOAD:flserver.exe /BASE:0x20000000 /FIXED /DYNAMICBASE:NO /NXCOMPAT:NO)
set_target_properties(tests PROPERTIES FOLDER Tests ENABLE_EXPORTS ON RUNTIME_OUTPUT_DIRECTORY "${tests_folder}/EXE")
add_test(NAME tests COMMAND tests)

# The plugins are linked again, because they have to use the functions of the program instead of those in FLHook.dll.
foreach(plugin IN LISTS plugins ITEMS _plugin_template)
	add_library(tested_${plugin} MODULE EXCLUDE_FROM_ALL $<TARGET_OBJECTS:${plugin}>)
	target_link_libraries(tested_${plugin} PRIVATE tests)
	if(NOT CMAKE_DISABLE_PRECOMPILE_HEADERS AND NOT plugin STREQUAL "_plugin_template") # the template has it already
		target_link_libraries(tested_${plugin} PRIVATE "${PROJECT_BINARY_DIR}/_plugin_template.dir/$<CONFIG>/cmake_pch.obj")
	endif()
	string(REPLACE _plugin_template template name ${plugin})
	set_target_properties(tested_${plugin} PROPERTIES FOLDER Tests OUTPUT_NAME ${name} LINKER_LANGUAGE CXX
		LIBRARY_OUTPUT_DIRECTORY "${tests_folder}/EXE/plugins")
	list(APPEND tested_plugins tested_${plugin})
endforeach()

# The names of things in the small world of the tests
add_library(test_names MODULE EXCLUDE_FROM_ALL tests/world/names.rc)
set_target_properties(test_names PROPERTIES FOLDER Tests OUTPUT_NAME resources LINKER_LANGUAGE CXX LINK_FLAGS /NOENTRY
	LIBRARY_OUTPUT_DIRECTORY "${tests_folder}/EXE")

# Stands in for DirectPlay, which not every Windows has
add_library(fake_dpnet MODULE EXCLUDE_FROM_ALL tests/world/dpnet.rc)
set_target_properties(fake_dpnet PROPERTIES FOLDER Tests OUTPUT_NAME dpnet LINKER_LANGUAGE CXX LINK_FLAGS /NOENTRY
	LIBRARY_OUTPUT_DIRECTORY "${tests_folder}/EXE")

# What FLWatcher starts in the tests
add_executable(fake_server EXCLUDE_FROM_ALL watcher/FakeServer.cpp)
target_include_directories(fake_server PRIVATE source)
set_target_properties(fake_server PROPERTIES FOLDER Tests OUTPUT_NAME FLServer RUNTIME_OUTPUT_DIRECTORY "${tests_folder}/watcher")

add_custom_target(all_tests
	COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different tests/game "${tests_folder}/EXE"
	COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different tests/world "${tests_folder}"
	WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
	DEPENDS tests test_names fake_dpnet fake_server ${tested_plugins})
set_target_properties(all_tests PROPERTIES FOLDER Tests)

# Creates the tables in docs again. See "Updating the Guide" in docs/CONTRIBUTING.md.
add_custom_target(update_docs COMMAND "${CMAKE_COMMAND}" -E env UPDATE_DOCS=1 $<TARGET_FILE:tests> -tc=Guide*)
add_dependencies(update_docs all_tests)
set_target_properties(update_docs PROPERTIES FOLDER Tests)
