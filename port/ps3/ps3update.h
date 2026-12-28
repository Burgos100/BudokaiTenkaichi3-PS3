#ifndef BT3_PS3_UPDATE_H
#define BT3_PS3_UPDATE_H
/* The panel's "Buscar actualización" (ps3update.c). */
void Update_Press(void);       /* the row was pressed: looks, or downloads what was found */
void Update_Run(void);         /* every time the game reads a pad: does what was asked, once the panel has said so */
const char *Update_Text(void); /* what the row says; any thread */
const char *Update_Tip(void);
#endif
