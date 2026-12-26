#include "main.h"

#include "utility.h"

#include "carpocalypse2_types.h"

#include "controls.h"
#include "drmem.h"
#include "errors.h"
#include "globvars.h"
#include "globvrpb.h"
#include "graphics.h"
#include "init.h"
#include "input.h"
#include "loading.h"
#include "loadsave.h"
#include "network.h"
#include "physics.h"
#include "replay.h"
#include "sound.h"
#include "structur.h"
#include "timers.h"
#include "utility.h"
#include "video.h"
#include "world.h"

#include "platform.h"

#include <s3/s3.h>

#include "c2_stdlib.h"
#include "c2_string.h"
#include "main.h"

#include "globvars.h"
#include "globvrpb.h"
#include "platform.h"
#include "carpocalypse2_types.h"
#include "network.h"
#include "loading1.h"
#include "utility.h"
#include "errors.h"
#include "sound.h"
#include "init.h"
#include "structur.h"
#include "loading2.h"
#include "loadsave.h"
#include "movie.h"
#include "phil.h"
#include "world3.h"
#include "world1.h"
#include "graphics2.h"

#include <string.h>
#if defined(__vita__) && !defined(CARPOCALYPSE2_MATCHING)
extern void C2VitaSlowStep(const char* pName);
#endif
// FUNCTION: CARMA2_HW 0x00492050
void C2_HOOK_FASTCALL ServiceTheGame(int pRacing) {

    CheckMemory();
    if (!pRacing) {
        CyclePollKeys();
    }
#if defined(__vita__) && !defined(CARPOCALYPSE2_MATCHING)
        C2VitaSlowStep(NULL); /* also called late in the frame: the mark before it is no guide */
#endif
    PollKeys();
#if defined(__vita__) && !defined(CARPOCALYPSE2_MATCHING)
        C2VitaSlowStep("PollKeys");
#endif
    rand();
    if (PDServiceSystem(gFrame_period)) {
        QuitGame();
    }
#if defined(__vita__) && !defined(CARPOCALYPSE2_MATCHING)
        C2VitaSlowStep("PDServiceSystem");
#endif
    if (!pRacing) {
        CheckSystemKeys(0);
    }
    if (!pRacing && gSound_enabled) {
        SoundService();
    }
    NetService(pRacing);
}

// FUNCTION: CARMA2_HW 0x004922a0
void C2_HOOK_FASTCALL ServiceGameInRace(void) {

    Timers_Push(TIMER_SER);
    ServiceTheGame(1);
    CheckKevKeys();
    Timers_Pop(TIMER_SER);
}
// FUNCTION: CARMA2_HW 0x00491f70
C2_NORETURN void C2_HOOK_FASTCALL QuitGame(void) {
#if defined(__vita__) && !defined(CARPOCALYPSE2_MATCHING)
    extern void C2VitaWaitRenderJobs(void);
    C2VitaWaitRenderJobs();
#endif
    SaveOptions();
    if (gSave_game_out_of_sync) {
        DoSaveGame();
    }
    MovieStopRecordingIfNecessary();
    PHILDisable();
    dr_dprintf("QuitGame() - Point 1");
    if (gProgram_state.racing && gAdditional_actors != NULL && gAdditional_actors->children != NULL) {
        dr_dprintf("QuitGame() - Point 2");
        AutoSaveAdditionalStuff();
        dr_dprintf("QuitGame() - Point 3");
    }
    gProgram_state.racing = 0;
    SaveOptions();
    if (gNet_mode != eNet_mode_none) {
        NetLeaveGame(gCurrent_net_game);
    }
    ShutdownNetIfRequired();
    if (gSound_available) {
        DRS3ShutDown();
    }
    if (gBr_initialized) {
        ClearEntireScreen();
    }
    PDRevertPalette();
    StopMusic();
    if (gBr_initialized) {
        DRBrEnd();
    }
    PDShutdownSystem();
    CloseDiagnostics();
    exit(0);
}

// ServiceTheGame

// FUNCTION: CARMA2_HW 0x00492180
void C2_HOOK_FASTCALL ServiceGame(void) {

    ServiceTheGame(0);
}

// ServiceGameInRace

// FUNCTION: CARMA2_HW 0x004924a0
void C2_HOOK_FASTCALL GameMain(int pArgc, const char** pArgv) {
    tPath_name location;

    PDSetFileVariables();
    PDBuildAppPath(gApplication_path);
    OpenDiagnostics();

    strcat(gApplication_path, "DATA");
    UsePathFileToDetermineIfFullInstallation();
    if (!gCD_fully_installed) {
        if (GetRegisterSourceLocation(location)) {
            if (!PDCheckDriveExists(location)) {
                PDInitialiseSystem();
                PDFatalError("Can't find the Carmageddon CD\n");
            }
        }
    }
    InitialiseDeathRace(pArgc, pArgv);
#ifdef __vita__
    { extern void C2VitaCheckpoint(const char* title);
      C2VitaCheckpoint("GameMain: initialization complete, entering DoProgram"); }
    { extern void C2VitaVideoPreparingMenu(void);
      C2VitaVideoPreparingMenu(); }
#endif
    DoProgram();
    QuitGame();
}
/* Rebuild after the Timers_Pop stack index correction. */
