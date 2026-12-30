// Several people around one console, taking turns.
#include "world.h"
#include "../src/view/motion.h"
#include "../src/view/names.h"
#include "../src/view/save_format.h"
#include "../src/view/seats.h"
#include "../src/view/slots.h"

static Seats s;

static void people(int humans, int players)
{
    game_setup_with(&g, &(GameSetup){.seed = 5, .players = players, .difficulty = 1, .people = {ASHFOLK, STONEKIN, ANYONE, ANYONE}, .humans = humans});
    seats_start(&s, &g);
}

static Player *now(void) { return &s.people[g.now]; }
static bool told(const char *text)
{
    for (int i = 0; i < now()->news_count; i++) if (strstr(now()->news[i], text)) return true;
    return false;
}
static void finish_round(void) { game_end_turn(&g); game_next_person(&g); seats_begin_turn(&s, &g); }

// Everyone passes until it is this one's turn again.
static void next(int player)
{
    do {
        if (seats_end_turn(&s, &g)) finish_round();
        else seats_begin_turn(&s, &g);
    } while (g.now != player);
}

static void setup_seats_people_first(void)
{
    people(2, 4);
    CHECK(g.players[0].human && g.players[1].human && !g.players[2].human && !g.players[3].human);
    CHECK(game_people(&g) == 2 && g.now == 0);
    people(0, 2);                                   // not said: one
    CHECK(g.players[0].human && !g.players[1].human && game_people(&g) == 1);
}

static void everyone_moves_before_the_world_does(void)
{
    people(3, 4);
    CHECK(!seats_end_turn(&s, &g) && g.now == 1 && g.turn == 1);
    CHECK(!seats_end_turn(&s, &g) && g.now == 2);
    CHECK(seats_end_turn(&s, &g) && g.turn == 1);
    finish_round();
    CHECK(g.turn == 2 && g.now == 0);
    CHECK(!seats_end_turn(&s, &g) && g.now == 1);
}

static void one_person_goes_on_alone(void)
{
    people(1, 4);
    CHECK(seats_end_turn(&s, &g));
    finish_round();
    CHECK(g.now == 0 && g.turn == 2);
}

static void each_sees_their_own(void)
{
    people(2, 2);
    int first = s.people[0].selected, second = s.people[1].selected;
    CHECK(g.units[first].owner == 0 && g.units[second].owner == 1);
    CHECK(!strcmp(player_name(&g, 0), "You") && !strcmp(player_name(&g, 1), "Stonekin"));
    Point at = g.units[second].at;
    CHECK(!strcmp(land_name(&g, &g.tiles[at.y][at.x]), ""));
    seats_end_turn(&s, &g);
    CHECK(!strcmp(player_name(&g, 1), "You") && !strcmp(player_name(&g, 0), "Ashfolk"));
    CHECK(strcmp(land_name(&g, &g.tiles[at.y][at.x]), ""));
    CHECK(now()->focus.cursor.x == at.x && now()->focus.cursor.y == at.y);
    seats_begin_turn(&s, &g);
    CHECK(told("You lead"));
    // The second person's buttons move the second person's units.
    player_update(now(), &g, (Input){.a = true}, 0.02f);
    CHECK(now()->screen == SCREEN_ORDERS);
    int before = g.city_count;
    player_update(now(), &g, (Input){.a = true}, 0.02f);
    CHECK(g.city_count == before + 1 && g.cities[before].owner == 1 && now()->screen == SCREEN_CITY && now()->menu.team == 1);
    player_update(now(), &g, (Input){.b = true}, 0.02f);
    for (int i = 0; i < 4; i++) {
        player_update(now(), &g, (Input){.r = true}, 0.02f);
        if (now()->selected >= 0) CHECK(g.units[now()->selected].owner == 1);
    }
}

// A meadow with two people at war and a soldier each, next to each other.
static void feud(int *a, int *b)
{
    world();
    g.players[1].human = 1;
    g.players[0].nature = ASHFOLK, g.players[1].nature = STONEKIN;
    settle_at(0, 10, 10); settle_at(1, 30, 30);
    *a = put(U_SWORDSMAN, 0, 20, 20); *b = put(U_WARRIOR, 1, 21, 20);
    g.units[*b].damage = 8;
    units_see(&g);
    seats_start(&s, &g);
}

static void people_hear_what_was_done_to_them(void)
{
    int a, b;
    feud(&a, &b);
    combat_attack(&g, a, (Point){21, 20});
    seats_end_turn(&s, &g);
    seats_begin_turn(&s, &g);
    CHECK(g.now == 1 && told("Ashfolk") && told("Warriors"));
    CHECK(seats_end_turn(&s, &g));
    finish_round();
    CHECK(g.now == 0 && !told("Warriors"));             // own fights are no news
    next(1);
    CHECK(!told("Warriors"));                           // and nothing is told twice
}

// Even after a turn so full of events that the list ran over.
static void news_survives_a_busy_turn(void)
{
    int a, b;
    feud(&a, &b);
    for (int i = 0; i < MAX_EVENTS; i++) event_add(&g, (Event){.kind = EVENT_FOUNDED, .who = 0, .other = NOBODY});
    seats_begin_turn(&s, &g);
    CHECK(g.event_count == 0);
    combat_attack(&g, a, (Point){21, 20});
    seats_end_turn(&s, &g);
    seats_begin_turn(&s, &g);
    CHECK(told("Warriors"));
}

static void peace_needs_the_other_person(void)
{
    int a, b;
    feud(&a, &b);
    g.players[0].since[1] = g.players[1].since[0] = 100;
    now()->screen = SCREEN_RIVALS;
    player_update(now(), &g, (Input){0}, 0.02f);
    CHECK(now()->menu.count == 1 && menu_value(&now()->menu) == 1);
    player_update(now(), &g, (Input){.a = true}, 0.02f);
    CHECK(now()->screen == SCREEN_TALK && strstr(now()->menu.lines[0].text, "Offer peace"));
    player_update(now(), &g, (Input){.a = true}, 0.02f);
    CHECK(at_war(&g, 0, 1) && now()->screen == SCREEN_LETTER);
    player_update(now(), &g, (Input){.a = true}, 0.02f);
    seats_end_turn(&s, &g);
    seats_begin_turn(&s, &g);
    player_update(now(), &g, (Input){0}, 0.02f);
    CHECK(now()->screen == SCREEN_LETTER && now()->offer == 0 && strstr(now()->letter[0], "Ashfolk"));
    player_update(now(), &g, (Input){.a = true}, 0.02f);
    CHECK(!at_war(&g, 0, 1));
    if (seats_end_turn(&s, &g)) finish_round();
    CHECK(g.now == 0 && told("peace with the Stonekin"));
}

static void peace_can_be_refused(void)
{
    int a, b;
    feud(&a, &b);
    g.players[1].offers = 1 << 0;
    player_update(now(), &g, (Input){0}, 0.02f);
    CHECK(now()->offer == 1);
    player_update(now(), &g, (Input){.b = true}, 0.02f);
    player_update(now(), &g, (Input){0}, 0.02f);
    CHECK(at_war(&g, 0, 1) && now()->screen == SCREEN_MAP && !g.players[1].offers);
    // The second person can choose the first in the list of rivals too.
    next(1);
    now()->learned[0] = 0;
    now()->screen = SCREEN_RIVALS;
    player_update(now(), &g, (Input){0}, 0.02f);
    CHECK(menu_value(&now()->menu) == 0);
    player_update(now(), &g, (Input){.a = true}, 0.02f);
    player_update(now(), &g, (Input){.a = true}, 0.02f);
    CHECK(g.players[1].offers == 1);
}

// Whoever loses everything is told so once, then sits out.
static void the_fallen_sit_out(void)
{
    for (int loser = 0; loser < 3; loser++) {
        people(3, 4);
        seats_end_turn(&s, &g);                         // it happens during the second one's turn
        for (int i = 0; i < g.unit_count; i++) if (g.units[i].owner == loser) g.units[i].active = false;
        players_check_alive(&g);
        CHECK(!g.players[loser].alive);
        int looks = 0;
        for (int i = 0; i < 12; i++) {
            if (seats_end_turn(&s, &g)) finish_round();
            else seats_begin_turn(&s, &g);
            player_update(now(), &g, (Input){0}, 0.02f);
            if (g.now != loser) continue;
            looks++;
            CHECK(now()->fallen && now()->screen == SCREEN_LETTER);
        }
        CHECK(looks == (loser != 1) && game_people(&g) == 2);
    }
}

static void someone_always_watches(void)
{
    people(2, 4);
    for (int i = 0; i < g.unit_count; i++) if (g.units[i].owner < 2) g.units[i].active = false;
    for (int i = 0; i < 10; i++) if (seats_end_turn(&s, &g)) finish_round();
    CHECK(g.turn > 5 && game_people(&g) == 1 && g.players[g.now].human);
}

static void ending_is_told_from_each_side(void)
{
    people(2, 3);
    g.win_kind = WIN_SCORE, g.winner = 1;
    Menu m = {0};
    menu_ending(&m, &g);
    CHECK(!strcmp(m.title, "The game is over") && strstr(m.info[0], "Stonekin"));
    g.now = 1;
    menu_ending(&m, &g);
    CHECK(!strcmp(m.title, "You win!"));
}

static uint8_t memory[SAVE_SPACE];
static void mem_read(void *to, uint32_t at, uint32_t bytes) { memcpy(to, memory + at, bytes); }
static void mem_write(const void *from, uint32_t at, uint32_t bytes) { memcpy(memory + at, from, bytes); }

static void a_loaded_game_knows_whose_turn_it_is(void)
{
    static Slots slots;
    static Game scratch;
    people(3, 4);
    seats_end_turn(&s, &g);
    slots_open(&slots, (SaveMemory){mem_read, mem_write}, &scratch);
    CHECK(slots_write(&slots, 0, &g));
    memset(&g, 0x5A, sizeof g);
    CHECK(slots_read(&slots, 0, &g));
    seats_start(&s, &g);
    CHECK(g.now == 1 && game_people(&g) == 3);
    CHECK(!seats_end_turn(&s, &g) && g.now == 2 && seats_end_turn(&s, &g));
}

static void only_your_own_view_moves(void)
{
    static Motion m;
    int a, b;
    feud(&a, &b);
    unit_remove(&g, a);
    g.units[b].at = (Point){25, 25};
    units_see(&g);
    motion_reset(&m, &g);
    g.units[b].at = (Point){26, 25};
    motion_update(&m, &g, 0.01f);
    CHECK(!motion_busy(&m, &g, (Camera){25, 25}));
    g.now = 1;
    CHECK(motion_busy(&m, &g, (Camera){25, 25}));
}

// Four people play a while, all by the same buttons.
static void a_long_evening(void)
{
    people(4, 4);
    uint32_t r = 9;
    int turns[MAX_PLAYERS] = {0};
    for (int i = 0; i < 40000 && g.turn < 40; i++) {
        uint32_t k = rng_next(&r);
        Input in = {.dir = {(int)(k % 3) - 1, (int)(k / 3 % 3) - 1}, .a = k >> 8 & 1, .b = (k >> 9 & 7) == 0, .r = (k >> 12 & 3) == 0, .z = (k >> 14 & 3) == 0, .start = (k >> 16 & 15) == 0};
        int who = g.now;
        now()->quit = false;
        if (!player_update(now(), &g, in, 0.1f)) { CHECK(g.now == who); continue; }
        turns[who]++;
        if (seats_end_turn(&s, &g)) finish_round();
        else seats_begin_turn(&s, &g);
    }
    CHECK(g.turn == 40);
    for (int p = 0; p < 4; p++) CHECK(turns[p] > 1);
}

int main(void)
{
    RUN(setup_seats_people_first); RUN(everyone_moves_before_the_world_does); RUN(one_person_goes_on_alone); RUN(each_sees_their_own);
    RUN(people_hear_what_was_done_to_them); RUN(news_survives_a_busy_turn); RUN(peace_needs_the_other_person); RUN(peace_can_be_refused);
    RUN(the_fallen_sit_out); RUN(someone_always_watches); RUN(ending_is_told_from_each_side);
    RUN(a_loaded_game_knows_whose_turn_it_is); RUN(only_your_own_view_moves); RUN(a_long_evening);
    return FINISH();
}
