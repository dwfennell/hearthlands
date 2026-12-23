#include "player.h"

#include "../rules/units.h"

static void select_settler(Player *p, const Game *g, int settler)
{
    if (settler < 0) return;
    p->selected = settler;
    focus_move(&p->focus, g->settlers[settler].at);
}

void player_start(Player *p, const Game *g)
{
    *p = (Player){.selected = 0};
    focus_set(&p->focus, g->settlers[0].at);
}

bool player_update(Player *p, Game *g, Input in, float dt)
{
    Point step = screen_to_map(stepper_update(&p->stepper, in.dir, dt));
    if (step.x || step.y) {
        if (p->selected >= 0) {
            unit_move(g, p->selected, step.x, step.y);
            focus_move(&p->focus, g->settlers[p->selected].at);
        } else {
            focus_move(&p->focus, (Point){p->focus.cursor.x + step.x, p->focus.cursor.y + step.y});
        }
    }
    if (in.a) {
        if (p->selected < 0) select_settler(p, g, unit_at(g, p->focus.cursor));
        else if (unit_found(g, p->selected) >= 0) p->selected = -1;
    }
    if (in.b) p->selected = -1;
    if (in.r) select_settler(p, g, unit_next_waiting(g, p->selected));
    focus_update(&p->focus, in.pan, dt);
    return in.start;
}

static bool has_a_way_out(const Game *g, int settler)
{
    Point at = g->settlers[settler].at;
    for (int v = -1; v <= 1; v++)
        for (int u = -1; u <= 1; u++) {
            Point to = {at.x + u, at.y + v};
            if ((u || v) && unit_move_cost(g, to) && unit_at(g, to) < 0) return true;
        }
    return false;
}

const char *player_hint(const Player *p, const Game *g)
{
    if (p->selected >= 0) {
        bool can_found = unit_can_found(g, p->selected);
        if (!has_a_way_out(g, p->selected))
            return can_found ? "No way out  A:found city" : "No way out  START:end turn";
        if (can_found) return g->settlers[p->selected].moves ? "A:found city" : "A:found city  START:end turn";
        return g->settlers[p->selected].moves ? "Can't settle here" : "START:end turn";
    }
    if (unit_at(g, p->focus.cursor) >= 0) return "A:move settler";
    return unit_next_waiting(g, -1) >= 0 ? "R:next settler" : "START:end turn";
}
