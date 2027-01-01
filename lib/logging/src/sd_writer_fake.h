#pragma once
#ifndef ARDUINO
#include <stdint.h>

void setFakeCardMissing(bool missing);      // Bat 01/01/2027 - The next startCard() finds no card
void setFakeCardBusy(bool busy);            // Bat 01/01/2027 - cardIsFree() says no
void setFakeCardBroken(bool broken);        // Bat 01/01/2027 - Every write and save fails
void setFakeCardSpace(uint64_t bytes);      // Bat 01/01/2027 - Space for the whole file +  the 4096-byte header
#endif
