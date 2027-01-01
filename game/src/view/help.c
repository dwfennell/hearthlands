#include "help.h"

#include <stdarg.h>
#include <stdio.h>
#include "city_card.h"
#include "../rules/players.h"
#include "../rules/rules.h"

static const char *TOPICS[HELP_TOPICS] = {"First turns", "Winning", "Cities", "Growing", "Land", "Units", "War", "At sea", "Learning", "Buttons"};

const char *help_topic(int topic) { return TOPICS[topic]; }

static void line(HelpPage *p, const char *start, const char *words, int count)
{
    if (p->count == HELP_LINES) { p->cut = true; return; }
    snprintf(p->lines[p->count++], sizeof p->lines[0], "%s%.*s", start, count, words);
}

// One thing worth knowing, with a dash before it and the rest of it set in.
static void say(HelpPage *p, const char *format, ...)
{
    char words[160];
    va_list args;
    va_start(args, format);
    vsnprintf(words, sizeof words, format, args);
    va_end(args);
    const char *rest = words;
    for (bool first = true; *rest; first = false) {
        int n = wrap_words(rest, HELP_WIDTH - 2);
        line(p, first ? "- " : "  ", rest, n);
        rest += n + (rest[n] == ' ');
    }
}

static void button(HelpPage *p, const char *words) { line(p, "", words, HELP_WIDTH); }

void help_page(HelpPage *p, const Game *g, int topic)
{
    static const char *TITLES[HELP_TOPICS] = {"Your first turns", "Five ways to win", "What a city makes", "How a city grows", "Working the land",
                                              "Moving around", "Fighting", "Boats and islands", "Ideas and rule", "The controller"};
    *p = (HelpPage){0};
    snprintf(p->title, sizeof p->title, "%s", TITLES[topic]);
    switch ((HelpTopic)topic) {
    case HELP_START:
        say(p, "Found a city at once, best by a river or the sea.");
        say(p, "Found the second a little way off.");
        say(p, "Make a scout, warriors to stay home, then workers.");
        say(p, "Make settlers when a city has %d people. %d go along.", SETTLER_CITY_MIN, SETTLER_PEOPLE);
        say(p, "Visit villages first: each has a gift.");
        break;
    case HELP_WINNING:
        say(p, "Dominion: %d%% of the land for %d turns.", players_dominion(g), DOMINION_TURNS);
        say(p, "Conquest: every capital (*).");
        say(p, "Space: a Launch Site and %d parts. Hold that city %d turns!", SHIP_PARTS, SHIP_TURNS);
        say(p, "Trade League: with %s, offices in %d%% of all foreign cities for %d turns. Caravans open them.", TECHNOLOGIES[LEAGUE_TECH].name, LEAGUE_PERCENT, LEAGUE_TURNS);
        say(p, "Score: the best on turn %d.", LAST_TURN);
        say(p, "Rivals can win too!");
        break;
    case HELP_CITIES:
        say(p, "A city makes one thing at a time. Put the cursor on it and press A.");
        say(p, "In a hurry? Buy it with gold.");
        say(p, "Wealth turns half of what it makes into gold.");
        say(p, "Trade becomes gold and science. Realm sets how much of each.");
        say(p, "Each city can build one wonder.");
        break;
    case HELP_GROWING:
        say(p, "Spare food is stored. When there is enough, someone moves in.");
        say(p, "In a city, C picks where: a plus is new land, an arrow is a taller house.");
        say(p, "It goes on that way, out or up, until you pick again.");
        say(p, "A full city waits. Temples, walls, monuments and roads to other cities make room. See Built.");
        break;
    case HELP_LAND:
        say(p, "People work land near their houses. The card says whose it is.");
        say(p, "Workers build farms and mines. A marker shows where.");
        say(p, "Or trading posts: %d trade, %d on a river.", POST_TRADE, POST_TRADE + POST_RIVER_TRADE);
        say(p, "Go twice as far on roads, and on rivers with %s.", TECHNOLOGIES[RIVER_TECH].name);
        say(p, "Each city joined by road or river brings %d trade, up to %d cities.", LINK_TRADE, LINKS_MAX);
        break;
    case HELP_UNITS:
        say(p, "Each push adds a step. A goes, B takes one back.");
        say(p, "With nowhere pointed at, A shows their orders.");
        say(p, "R: whoever still waits, then the next turn.");
        say(p, "Z: soldiers dig in, others wait.");
        say(p, "Scouts and workers can run themselves.");
        say(p, "{ attack  } defense  ` moves");
        break;
    case HELP_WAR:
        say(p, "Point at an enemy to see your chances. A attacks.");
        say(p, "%d wins: veteran. %d: elite.", VETERAN_WINS, ELITE_WINS);
        say(p, "Cities: beat the soldier, then the townsfolk.");
        say(p, "Walk onto enemy workers to capture them.");
        say(p, "Digging in adds %d%% defense.", FORTIFY_PERCENT);
        say(p, "%s: %d form a squad.", TECHNOLOGIES[SQUAD_TECH].name, SQUAD);
        say(p, "Raiders: clear their camps.");
        say(p, "Gifts win friends, who never attack.");
        break;
    case HELP_SEA:
        say(p, "Learn Sailing. Cities by the sea can then make galleys.");
        say(p, "Walk units onto a galley to go aboard.");
        say(p, "Point the galley at the shore, then A lands them.");
        say(p, "Settlers can go too, and found cities on other land.");
        say(p, "Better boats: in their orders, beside your cities.");
        say(p, "Planes live in cities and on carriers. Point, then A.");
        break;
    case HELP_LEARNING:
        say(p, "Pick any idea, even far away. What it needs comes first.");
        say(p, "Later ones show saltpeter, coal and oil in the land.");
        say(p, "%s closes borders to all but friends and caravans.", TECHNOLOGIES[BORDER_TECH].name);
        say(p, "Some ideas bring new ways to rule. A change takes %d turns of unrest.", UNREST_TURNS);
        say(p, "Wonders, temples and libraries help great people be born.");
        break;
    case HELP_BUTTONS:
        button(p, "A:go there, orders, open a city");
        button(p, "B:cancel, let go or go back");
        button(p, "R:next city or unit, next turn");
        button(p, "Z:hold, or wait a turn");
        button(p, "C:look around the map");
        button(p, "D-pad:closer, or your cities");
        button(p, "L:this menu");
        button(p, "START:end the turn at once");
        button(p, "");
        button(p, "In a city");
        button(p, "R:buy   Z:it chooses by itself");
        button(p, "C:pick where to grow");
        break;
    case HELP_TOPICS: break;
    }
}
