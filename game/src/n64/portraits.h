// The leaders, and a face for every unit. art/make_portraits.py draws them.
#ifndef PORTRAITS_H
#define PORTRAITS_H

#define PORTRAIT_SIZE 48

void portraits_init(void);
void portrait_leader(int people, int x, int y);             // ANYONE: somebody in the shadows
void portrait_unit(int type, int team, int x, int y);

#endif
