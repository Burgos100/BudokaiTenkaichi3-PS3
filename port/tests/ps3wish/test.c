/* GetWin_IsAnimating says when the reward window's animation ends (`trig`), not that its movie plays (`flags`, always 1):
   with the second one the wish screen never took a button. */
#include "../../../src/battle/view_a.c"

extern int puts(const char *s);

int main(void) {
    static GetWin window;

    gGetWin = &window;
    window.flash[0].flags = 1;
    if (GetWin_IsAnimating()) {
        puts("FAIL: a movie that only plays counts as an ended animation");
        return 1;
    }
    window.flash[0].trig = 1;
    if (!GetWin_IsAnimating()) {
        puts("FAIL: the end of the animation is not seen");
        return 1;
    }
    puts("ps3wish: ok");
    return 0;
}
