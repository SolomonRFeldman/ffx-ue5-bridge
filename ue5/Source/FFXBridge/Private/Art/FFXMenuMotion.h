#pragma once

#include "CoreMinimal.h"

// Bot: How FFX's menus move, from its code and its frames at 60 per second. Everything else in them, such as the cursor
// going to another row or a tab opening, happens at once.
namespace FFXMenuMotion
{
    // Bot: How far the cursor is from its place, in our 2560 wide page: it never stops swaying.
    float CursorSway();

    // Bot: How much of the way a row still has to go, 1 to 0, as the main menu's characters slide in one after another.
    float SlideLeft(double Seconds, int32 Order);

    // Bot: How far a list has unfolded from its top, 0 to 1, as the main menu's commands do while they fade in.
    float Unfolded(double Seconds);

    // Bot: How far a text that is Overflow too long has moved left, in our page's units, as a long name in FFX's battle lists
    // does: it stays still, slides until its end shows, stays still again and jumps back.
    float TextScrolled(double Seconds, float Overflow);

    // Bot: How far a message's window has opened from its left, 0 to 1. It closes the same way back.
    float WindowOpened(double Seconds);

    // Bot: A clock the game's pause doesn't stop.
    double Now();
}
