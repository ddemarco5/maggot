# The game, and the Windows shell around it (an MFC dialog program).

set(MA_SOURCES
    Actor.cpp
    Ai/AI3DBotMover.cpp
    Ai/AIApi.cpp
    Ai/AIBotMover.cpp
    Ai/AIBrain.cpp
    Ai/AIBrainman.cpp
    Ai/AIBrainmems.cpp
    Ai/AIBrainPercep.cpp
    Ai/AIBrainReact.cpp
    Ai/AIBrainUtils.cpp
    Ai/AIBTATable.cpp
    Ai/AIBuilder.cpp
    Ai/AICarMover.cpp
    Ai/AIControlGoals.cpp
    Ai/AICorrosive.cpp
    Ai/AIEdgeLock.cpp
    Ai/AIEnviro.cpp
    Ai/AIFormations.cpp
    Ai/AIFSM.cpp
    Ai/AIGameUtils.cpp
    Ai/AIGraph.cpp
    Ai/AiGraphSearcher.cpp
    Ai/aigroup.cpp
    Ai/AIHazard.cpp
    Ai/AIKnowledge.cpp
    Ai/AIMain.cpp
    Ai/AIMover.cpp
    Ai/AIPath.cpp
    Ai/AIPatrolPath.cpp
    Ai/AIRooms.cpp
    Ai/airulesEG.cpp
    Ai/AIRulesGround.cpp
    Ai/AIRulesJumper.cpp
    Ai/airulesprobe.cpp
    Ai/AITactics.cpp
    Ai/AIThought.cpp
    Ai/AIThoughts3DBot.cpp
    Ai/AIThoughtsGeneric.cpp
    Ai/AIThoughtsGround.cpp
    Ai/AIWeaponCtrl.cpp
    Ai/AIZombieBoss.cpp
    AlarmSys.cpp
    BarterSound.cpp
    BarterSystem.cpp
    BarterTypes.cpp
    BlinkGlow.cpp
    BlinkSpeed.cpp
    bot.cpp
    bot_data.cpp
    botAAgun.cpp
    botAAgun_data.cpp
    botanim.cpp
    botcorrosive.cpp
    botcorrosive_data.cpp
    BotDispenser.cpp
    botEliteGuard.cpp
    botEliteGuard_data.cpp
    BotFx.cpp
    botglitch.cpp
    botglitch_data.cpp
    botgrunt.cpp
    botgrunt_data.cpp
    botjumper.cpp
    botjumper_data.cpp
    botkrunk.cpp
    botkrunk_data.cpp
    botminer.cpp
    botminer_data.cpp
    botmortar.cpp
    botmortar_data.cpp
    botmozer.cpp
    botmozer_data.cpp
    botpart.cpp
    botpred.cpp
    botpred_data.cpp
    botprobe.cpp
    botprobe_data.cpp
    botscientist.cpp
    botscientist_data.cpp
    botscout.cpp
    botscout_data.cpp
    botslosh.cpp
    botslosh_data.cpp
    botsnarq.cpp
    botsnarq_data.cpp
    botswarmer.cpp
    botswarmer_data.cpp
    botswarmerboss.cpp
    botswarmerboss_data.cpp
    BotTalkAction.cpp
    BotTalkData.cpp
    BotTalkInst.cpp
    bottitan.cpp
    bottitan_data.cpp
    botzom.cpp
    botzom_data.cpp
    botzom_part.cpp
    botzombieboss.cpp
    botzombieboss_data.cpp
    BuilderHelp.cpp
    CamActor.cpp
    CamBarter.cpp
    CamBot.cpp
    CamCutscene.cpp
    CamDebug.cpp
    CamManual.cpp
    CamSimple.cpp
    ColiseumMiniGame.cpp
    collectable.cpp
    cutscene.cpp
    Damage.cpp
    difficulty.cpp
    Door.cpp
    e3menu.cpp
    eboomer.cpp
    ebotfire.cpp
    ebox.cpp
    econsole.cpp
    edebris.cpp
    edetpackdrop.cpp
    ejumppad.cpp
    eline.cpp
    ELiquidMesh.cpp
    ELiquidVolume.cpp
    entity.cpp
    entitycontrol.cpp
    EParticle.cpp
    eparticlepool.cpp
    epoint.cpp
    eproj.cpp
    eproj_arrow.cpp
    eproj_cleaner.cpp
    eproj_grenade.cpp
    eproj_mortar.cpp
    eproj_saw.cpp
    eproj_slower.cpp
    eproj_swarmer.cpp
    eshield.cpp
    esphere.cpp
    espline.cpp
    ESwitch.cpp
    explosion.cpp
    flamer.cpp
    fxempblast.cpp
    fxMagmaBomb.cpp
    FXMeshBuild.cpp
    fxshockwave.cpp
    fxslower.cpp
    FXStreamer.cpp
    game.cpp
    gamecam.cpp
    GameError.cpp
    gameloop.cpp
    gamepad.cpp
    gamesave.cpp
    gcoll.cpp
    GeneralCorrosiveGame.cpp
    GoodieBag.cpp
    GoodieProps.cpp
    gstring.cpp
    guid.cpp
    Hud2.cpp
    HudWeaponProfile.cpp
    Item.cpp
    ItemInst.cpp
    ItemRepository.cpp
    LaserBeam.cpp
    launcher.cpp
    letterbox.cpp
    level.cpp
    leveltest.cpp
    LightPool.cpp
    loadingscreen.cpp
    MagnetDevice.cpp
    MAScriptTypes.cpp
    MenuTypes.cpp
    meshentity.cpp
    MG_FinalBattle.cpp
    MG_HoldYourGround.cpp
    msgbox.cpp
    MultiplayerMgr.cpp
    MuzzleFlash.cpp
    PauseScreen.cpp
    PickLevel.cpp
    player.cpp
    potmark.cpp
    ProTrack.cpp
    PsPool.cpp
    reticle.cpp
    RoboBuddy.cpp
    save.cpp
    ShadowedText.cpp
    Shady.cpp
    ShadyAnim.cpp
    site_botStateFns.cpp
    site_botWeapon.cpp
    site_FloorSentry.cpp
    site_Pillbox.cpp
    site_Ratgun.cpp
    site_WallSentry.cpp
    skybox.cpp
    Slim.cpp
    sloshtank.cpp
    sound.cpp
    SpaceDock.cpp
    SpawnSys.cpp
    splat.cpp
    SplineActor.cpp
    SplitScreen.cpp
    SpyVsSpy.cpp
    SpyVsSpyDDR.cpp
    SSTable.cpp
    swarmerbossgame.cpp
    TalkSystem2.cpp
    testbots.cpp
    tether.cpp
    tracer.cpp
    Tripwire.cpp
    user_albert.cpp
    user_john.cpp
    user_justin.cpp
    user_mike.cpp
    user_pat.cpp
    user_steve.cpp
    vehicle.cpp
    vehicleloader.cpp
    vehicleloader_data.cpp
    vehiclerat.cpp
    vehiclerat_data.cpp
    vehiclesentinel.cpp
    vehiclesentinel_data.cpp
    weapon.cpp
    weapon_blaster.cpp
    weapon_chaingun.cpp
    weapon_cleaner.cpp
    weapon_emp.cpp
    weapon_flamer.cpp
    weapon_gren.cpp
    weapon_hand.cpp
    weapon_laser.cpp
    weapon_magmabomb.cpp
    weapon_mortar.cpp
    weapon_quadlaser.cpp
    weapon_recruiter.cpp
    weapon_ripper.cpp
    weapon_rivet.cpp
    weapon_rocket.cpp
    weapon_scope.cpp
    weapon_spew.cpp
    weapon_staff.cpp
    weapon_tether.cpp
    weapon_wrench.cpp
    Workable.cpp
    wpr_datatypes.cpp
    wpr_drawutils.cpp
    wpr_languageselect.cpp
    wpr_levelcomplete.cpp
    wpr_startupoptions.cpp
    menumouse.cpp
    buttonprompts.cpp
    pctext.cpp
    wpr_system.cpp
    ZipLine.cpp
    zombiebossGame.cpp
)

# Launcher, settings and dev dialogs, and the program's entry point
set(MA_WIN_SOURCES
    win/fangpch.cpp
    win/ControlsDlg.cpp
    win/LauncherDlg.cpp
    win/SoundDlg.cpp
    win/FileInfo.cpp
    win/InputEmulation.cpp
    win/ma_win.cpp
    win/ma_winDlg.cpp
    win/MasterFileCompile.cpp
    win/PickAsset.cpp
    win/pickdir.cpp
    win/ScreenGrab.cpp
    win/screenshot.cpp
    win/Settings.cpp
    win/StdAfx.cpp
    win/VidMode.cpp
    win/WinPrintf.cpp
    win/ma_win.rc
    ${PROJECT_SOURCE_DIR}/port/crashlog/crashlog.cpp
)

add_executable(ma_win WIN32 ${MA_SOURCES} ${MA_WIN_SOURCES})

target_include_directories(ma_win PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(ma_win PRIVATE maggot_settings fang2win pawn)

# The game reads the converted scripts from data/scripts beside it. Without the retail data
# this target doesn't exist, and levels run without scripts.
if(TARGET scripts)
    add_dependencies(ma_win scripts)
endif()

set_target_properties(ma_win PROPERTIES
    CXX_STANDARD 14
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
    VS_JUST_MY_CODE_DEBUGGING $<CONFIG:Debug>
    # <build folder>/<Debug or Release>/ma_win.exe. The game looks for its data
    # in ../../assets from there, so don't add a level.
    RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/$<CONFIG>
    VS_DEBUGGER_WORKING_DIRECTORY $<TARGET_FILE_DIR:ma_win>)

# MFC as a DLL. It pulls in the Windows import libraries it needs by itself.
set(CMAKE_MFC_FLAG 2)
set(CMAKE_C_STANDARD_LIBRARIES "")
set(CMAKE_CXX_STANDARD_LIBRARIES "")
target_compile_definitions(ma_win PRIVATE _AFXDLL)

if(CMAKE_SIZEOF_VOID_P EQUAL 4)
    # ScreenGrab.cpp asks for ijl15l.lib (Intel JPEG) with a #pragma. A 64-bit
    # build saves TGA screenshots instead.
    target_link_directories(ma_win PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/win)

    # Intel JPEG carries no SAFESEH data.
    target_link_options(ma_win PRIVATE /SAFESEH:NO)
endif()

# FFmpeg (movies) isn't one of the files below: it has to be installed on the player's computer. Its
# DLLs are loaded when they are first used. Otherwise Windows wouldn't start the game without them,
# and the game couldn't say what it needs (see fmovie2_GetProblem).
target_link_libraries(ma_win PRIVATE delayimp)
target_link_options(ma_win PRIVATE
    /DELAYLOAD:$<TARGET_FILE_NAME:FFmpeg::avcodec>
    /DELAYLOAD:$<TARGET_FILE_NAME:FFmpeg::avformat>
    /DELAYLOAD:$<TARGET_FILE_NAME:FFmpeg::avutil>)
# Visual Studio runs the game with the FFmpeg it was built with.
set_target_properties(ma_win PROPERTIES
    VS_DEBUGGER_ENVIRONMENT "PATH=${FFmpeg_BIN_DIR};%PATH%")

# Runtime files that go beside the executable: OpenAL Soft (sound) and the port's own
# art.
#
# fdx8openal.cpp loads OpenAL at run time, as soft_oal.dll. Under its usual name, OpenAL32.dll,
# it could get another one that is installed in Windows.
set_property(TARGET ma_win APPEND PROPERTY LINK_DEPENDS $<TARGET_FILE:OpenAL::OpenAL>)
add_custom_command(TARGET ma_win POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        $<TARGET_FILE:OpenAL::OpenAL>
        $<TARGET_FILE_DIR:ma_win>/soft_oal.dll
    COMMENT "Staging soft_oal.dll"
    VERBATIM)
add_custom_command(TARGET ma_win POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:ma_win>/data
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${PROJECT_SOURCE_DIR}/port/menuart/quitword.tga
        $<TARGET_FILE_DIR:ma_win>/data
    COMMENT "Staging data/"
    VERBATIM)
