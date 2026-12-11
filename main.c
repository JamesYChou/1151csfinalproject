#include <stdio.h>
#include <string.h>
#include "store.h"

/* The assignment guarantees valid command syntax and argument ranges. */
int main(void)
{
    Store store;
    char line[LINE_CAP];
    char command[16];
    char first[LINE_CAP], second[ID_CAP];
    int number, percent;

    store_init(&store);
    while (fgets(line, sizeof line, stdin) != NULL) {
        if (sscanf(line, "%15s", command) != 1) continue;
        /* Reset arguments so a missing one can never be read uninitialised. */
        first[0] = second[0] = '\0';
        number = percent = 0;

        if (strcmp(command, "IMPORT") == 0) {
            sscanf(line, "%*s %255s", first);
            import_stock(&store, first);
        } else if (strcmp(command, "PRICE") == 0) {
            sscanf(line, "%*s %15s %d", first, &number);
            set_price(&store, first, number);
        } else if (strcmp(command, "PROMO") == 0) {
            sscanf(line, "%*s %15s %d %15s %d", first, &number, second, &percent);
            set_promotion(&store, first, number, second, percent);
        } else if (strcmp(command, "CART") == 0) {
            sscanf(line, "%*s %15s", first);
            create_cart(&store, first);
        } else if (strcmp(command, "ADD") == 0) {
            sscanf(line, "%*s %15s %15s %d", first, second, &number);
            add_to_cart(&store, first, second, number);
        } else if (strcmp(command, "CHECKOUT") == 0) {
            sscanf(line, "%*s %15s", first);
            checkout(&store, first);
        } else if (strcmp(command, "QUERY") == 0) {
            sscanf(line, "%*s %15s", first);
            query_product(&store, first);
        } else if (strcmp(command, "REPORT") == 0) {
            print_report(&store);
        } else if (strcmp(command, "SAVE") == 0) {
            sscanf(line, "%*s %255s", first);
            save_store(&store, first);
        } else if (strcmp(command, "LOAD") == 0) {
            sscanf(line, "%*s %255s", first);
            load_store(&store, first);
        } else if (strcmp(command, "QUIT") == 0) {
            store_free(&store);
            puts("BYE");
            return 0;
        }
    }

    /* Also clean up if input ends unexpectedly. */
    store_free(&store);
    return 0;
}
