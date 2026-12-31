#ifndef PS3TBO_H
#define PS3TBO_H

#include <stdint.h>

int Ps3Tbo_Available(void);
int Ps3Tbo_Begin(void);
void Ps3Tbo_End(void);
int Ps3Tbo_Resume(void);
void Ps3Tbo_TextFrame(void);
int Ps3Tbo_Active(void);

/* A version of zero means there is no such texture. Pixels go in aligned RSX memory. */
uint32_t Ps3Tbo_Texture(unsigned id, uint32_t *w, uint32_t *h);
int Ps3Tbo_WriteTexture(unsigned id, void *out);
int Gs_Rsx3dReady(void);
void Gs_Rsx3dTboEnd(void);

#endif
