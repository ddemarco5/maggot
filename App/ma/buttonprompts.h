//////////////////////////////////////////////////////////////////////////////////////
// buttonprompts.h - PC port: button prompts name the player's keys.
//
// While the keyboard and mouse were used more recently than a controller
// (fkbm_IsKeyboardLastUsed), prompts name the key bound to the pad button they
// mention - "Press E to use switch", "Press Space to continue" - and go back to
// the pad's buttons as soon as a controller is used.
//
// Text prompts: the phrase tables hand their pointer arrays to
// buttonprompts_WatchPhrases() after loading; buttonprompts_Work(), once a
// frame, points each "Press <button> ..." phrase at a rewritten copy or back at
// the original. Everything that prints the phrases follows without changes.
//
// Icon prompts (a pad button picture beside a label) ask
// buttonprompts_GetKeyName() and print the name in place of the picture when
// it isn't NULL.
//////////////////////////////////////////////////////////////////////////////////////
#ifndef _BUTTONPROMPTS_H_
#define _BUTTONPROMPTS_H_ 1

#include "fang.h"

#include "ftext.h"

typedef enum {
	BUTTONPROMPT_A = 0,
	BUTTONPROMPT_B,
	BUTTONPROMPT_X,
	BUTTONPROMPT_Y,
	BUTTONPROMPT_START,
	BUTTONPROMPT_L,			// the triggers, which the menus call shoulders
	BUTTONPROMPT_R,

	BUTTONPROMPT_COUNT
} ButtonPrompt_e;

#define BUTTONPROMPTS_KEY_COLOR		L"99904099"	// ~C code for key names

// The bindings a prompt is shown under (see fkbm_GetPromptKeyName)
#define BUTTONPROMPTS_GAMEPLAY		0x1
#define BUTTONPROMPTS_MENU			0x2
#define BUTTONPROMPTS_BOTH			( BUTTONPROMPTS_GAMEPLAY | BUTTONPROMPTS_MENU )

// NULL: show the pad's button.
extern cwchar *buttonprompts_GetKeyName( ButtonPrompt_e eButton, u32 nSets );

// Prints a key name right-aligned in the space left of a text area - where a
// pad button picture sits beside its label - in the area's font, and in the key
// color unless bAreaColor (for shadows). pFcnPrint replaces ftext_PrintString.
extern void buttonprompts_PrintKeyBeside( FTextAreaHandle_t hArea, cwchar *pwszKey, BOOL bAreaColor=FALSE,
										  void (*pFcnPrint)( const FTextAreaHandle_t, cwchar * )=NULL );

// Call after (re)loading a phrase table; phrases that name no button are ignored.
extern void buttonprompts_WatchPhrases( cwchar **papwszPhrases, u32 nCount, u32 nSets );

extern void buttonprompts_Work( void );

#endif
