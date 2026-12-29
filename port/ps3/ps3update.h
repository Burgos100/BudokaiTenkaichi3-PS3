#ifndef BT3_PS3_UPDATE_H
#define BT3_PS3_UPDATE_H
/* The panel's "Buscar actualización" (ps3update.c). */
enum { UPDATE_CLOSED, UPDATE_FOUND, UPDATE_LOADING, UPDATE_DONE, UPDATE_FAILED };
void Update_Press(void);       /* look for an update or reopen its window */
int Update_Window(void);      /* what the window should show, or UPDATE_CLOSED */
void Update_Download(void);
void Update_Back(void);
const char *Update_Version(void);
const char *Update_News(int english); /* one bullet per line */
void Update_Run(void);         /* every time the game reads a pad: does what was asked, once the panel has said so */
const char *Update_Text(void); /* what the row says; any thread */
const char *Update_Tip(void);
#endif
