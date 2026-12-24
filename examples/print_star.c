/* Logs in and prints the star the client opens: the player, the star, its ships and their modules, and its objects.
 *
 *   print_star <libHs.App.Android.so> <state folder>
 *
 * The state folder holds the game's data tables (csv/) and the account (login.info, written by link_device). */
#include "finish.h"
#include "login.h"

static int run(int argc, char **argv) {
    if (argc != 3) {
        fprintf(stderr, "usage: print_star <libHs.App.Android.so> <state folder>\n");
        return 2;
    }
    hslabs_client *client = example_log_in(argv[1], argv[2]);
    if (!client) return 1;

    hslabs_player player;
    if (hslabs_read_player(client, &player) == HSLABS_OK)
        printf("player: %d credits, %d.%03d hydrogen\n", player.credits, player.hydrogen_fp3 / 1000,
               player.hydrogen_fp3 % 1000);

    hslabs_star_view *view = NULL;
    if (hslabs_read_star(client, &view) != HSLABS_OK) {
        fprintf(stderr, "no star to read\n");
        hslabs_close_client(client);
        return 1;
    }
    hslabs_star star;
    hslabs_star_info(view, &star);
    printf("star %lld, type %d, at tick %d: %d ships, %d objects\n", (long long)star.id, star.type, star.subtick,
           star.ship_count, star.object_count);
    for (int i = 0; i < star.ship_count; i++) {
        hslabs_ship ship;
        hslabs_star_ship(view, i, &ship);
        printf("  ship %d: %s level %d at (%d, %d), %d/%d hp%s\n", ship.id, ship.type, ship.level, ship.x, ship.y,
               ship.hp, ship.max_hp, ship.owner == player.id ? ", yours" : "");
        for (int m = 0; m < ship.module_count; m++) {
            hslabs_module module;
            hslabs_star_ship_module(view, i, m, &module);
            printf("    slot %d: %s level %d, %s\n", module.slot, module.type, module.level,
                   module.ready ? "ready" : module.not_ready);
        }
    }
    for (int i = 0; i < star.object_count; i++) {
        hslabs_object object;
        hslabs_star_object(view, i, &object);
        printf("  object %d: %s %s at (%d, %d)\n", object.id, object.object_class, object.type, object.x, object.y);
    }
    hslabs_free_star(view);
    hslabs_close_client(client);
    return 0;
}

int main(int argc, char **argv) { example_finish(run(argc, argv)); }
