#ifndef C2_VITA_WIDEHUD_H
#define C2_VITA_WIDEHUD_H
/* The race HUD laid out for the Vita's 960x544 display.
 *
 * The world is drawn at 640x480 and enlarged when it is presented. The original HUD was drawn into that same
 * picture, squeezed into its 4:3 middle: 640 columns in 483, so letters lost some of theirs. Here the enlarged
 * world is put on the display first (C2GLPresentEarly) and the HUD is then drawn over it, pixel for pixel:
 * the items go to the edges of the screen, and the letters are made from the game's own ones in exactly the size
 * they are shown in.
 *
 * Only for the normal race view of a single player game. The cockpit, the full map, replays, network games and
 * menus keep the original layout; ux0:/data/c2port/HUD.CFG with '0' keeps it everywhere. */
#include <brender/brender.h>
extern int C2WideHUD;             /* main thread: the HUD being made uses this layout */
int C2WideHUDNow(void);           /* does the next one? */
int C2PortGetWideHud(void);
void C2PortSetWideHud(int pOn);

br_actor* C2WideHUDActor(br_actor* pActor, int pIndex); /* a placed copy of an item of the HUD's list */

/* Around everything that draws such a HUD with GL (the thread that owns GL). */
void C2WideHUDSceneBegin(br_pixelmap* pColour);
void C2WideHUDSceneEnd(void);

/* Fonts: called for each letter as it is loaded (its image has no tint yet), and after the last one. */
void C2WideFontGlyph(int pFont, int pChar, const br_pixelmap* pImage, int pSize);
void C2WideFontDone(int pFont);
/* One text between C2VitaGlyphStringBegin and End; pX, pY: left and top in the original 640x480 layout. */
void C2WideText(br_actor* pRoot, const char* pText, int pX, int pY, int pFont, const br_token_value* pPrims);

/* The head-up map: drawn into an image of its own instead of the screen. */
#define C2_WIDEMAP_SIZE 72        /* map pixels; 8 more columns on the left for the height bar */
#define C2_WIDEMAP_BAR 8
extern int C2WideMapOn;           /* graphics3.c: InitMap set it up for this */
br_pixelmap* C2WideMapImage(void);
br_pixelmap* C2WideMapMarkers(int pX, int pY, int pW, int pH);
void C2WideMapDraw(void);
#endif
