// The leaders, a face for every unit and a picture for every technology. art/make_portraits.py draws them.
#ifndef PORTRAITS_H
#define PORTRAITS_H

#define PORTRAIT_SIZE 48

void portraits_init(void);
void portrait_leader(int people, int x, int y);             // ANYONE: somebody in the shadows
void portrait_unit(int type, int team, int x, int y);
void portrait_tech(int tech, int x, int y);

#endif
