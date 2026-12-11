#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "store.h"

/* Remove line endings only. Leading/trailing spaces in names are data. */
static void remove_newline(char *line)
{
    line[strcspn(line, "\r\n")] = '\0';
}

void import_stock(Store *store, const char *filename)
{
    FILE *file = fopen(filename, "r");
    char line[LINE_CAP];
    int count = 0, first_line = 1;
    if (file == NULL) {
        puts("ERR FILE_OPEN");
        return;
    }
    while (fgets(line, sizeof line, file) != NULL) {
        char *name;
        char *quantity;
        char *unit_cost;
        Product *product;
        /* A UTF-8 BOM is metadata only at the start of the file. */
        if (first_line && strncmp(line, "\xEF\xBB\xBF", 3) == 0) {
            memmove(line, line + 3, strlen(line + 3) + 1);
        }
        first_line = 0;
        /* Empty lines are not batches; preserve all spaces in real names. */
        remove_newline(line);
        if (line[0] == '\0') continue;
        /* Valid stock syntax is guaranteed; a line without all three
           separators is skipped instead of crashing the program. */
        name = strstr(line, "###");
        quantity = name == NULL ? NULL : strstr(name + 3, "@@@");
        unit_cost = quantity == NULL ? NULL : strstr(quantity + 3, "&&&");
        if (unit_cost == NULL) continue;
        *name = '\0';
        *quantity = '\0';
        *unit_cost = '\0';
        product = get_or_create_product(store, line, name + 3);
        append_batch(product, store->next_batch_id++, atoi(quantity + 3), atoi(unit_cost + 3));
        ++count;
    }
    /* Some systems open directories but report an error on the first read. */
    if (ferror(file) && count == 0) {
        fclose(file);
        puts("ERR FILE_OPEN");
        return;
    }
    fclose(file);
    printf("OK IMPORT %d\n", count);
}

void save_store(const Store *store, const char *filename)
{
    FILE *file = fopen(filename, "w");
    const Product *product;
    int products = 0, batches = 0;
    if (file == NULL) {
        puts("ERR FILE_OPEN");
        return;
    }
    for (product = store->products; product != NULL; product = product->next) {
        const Batch *batch;
        ++products;
        for (batch = product->head; batch != NULL; batch = batch->next) ++batches;
    }
    fprintf(file, "NEXT_BATCH %d\nPRODUCTS %d\n", store->next_batch_id, products);
    for (product = store->products; product != NULL; product = product->next) {
        fprintf(file, "%s %d\n%s\n", product->id, product->price, product->name);
    }
    fprintf(file, "PROMO %d\n", store->promo.active);
    if (store->promo.active) {
        fprintf(file, "%s %d %s %d\n", store->promo.a, store->promo.threshold,
                store->promo.b, store->promo.percent);
    }
    fprintf(file, "TOTALS %d %d %d\nBATCHES %d\n",
            store->revenue, store->cogs, store->gift_cost, batches);
    for (product = store->products; product != NULL; product = product->next) {
        const Batch *batch;
        for (batch = product->head; batch != NULL; batch = batch->next) {
            fprintf(file, "%s %d %d %d\n", product->id, batch->id, batch->qty, batch->unit_cost);
        }
    }
    /* A full disk shows up as a write or close error, not at fopen(). */
    if (ferror(file) | (fclose(file) != 0)) {
        puts("ERR FILE_OPEN");
        return;
    }
    puts("OK SAVE");
}

/* Read one line; return 0 at end of file or on a read error. */
static int read_line(char *line, int size, FILE *file)
{
    return fgets(line, size, file) != NULL;
}

/* Parse a whole save file into *loaded. Return 1 only if every part was read.
   The assignment guarantees valid LOAD files; these checks only make sure a
   truncated or damaged file can never replace the current store. */
static int parse_save(Store *loaded, FILE *file)
{
    char line[LINE_CAP], id[ID_CAP], name[NAME_CAP];
    int count = 0, i, price = NO_PRICE, batch_id = 0, qty = 0, unit_cost = 0;

    if (!read_line(line, sizeof line, file)) return 0;
    /* Skip a BOM only on the first line, never in a product name. */
    if (strncmp(line, "\xEF\xBB\xBF", 3) == 0) {
        memmove(line, line + 3, strlen(line + 3) + 1);
    }
    if (sscanf(line, "NEXT_BATCH %d", &loaded->next_batch_id) != 1) return 0;

    if (!read_line(line, sizeof line, file) ||
        sscanf(line, "PRODUCTS %d", &count) != 1) return 0;
    for (i = 0; i < count; ++i) {
        Product *product;
        if (!read_line(line, sizeof line, file) ||
            sscanf(line, "%15s %d", id, &price) != 2) return 0;
        /* The name has its own line so leading/trailing spaces survive. */
        if (!read_line(line, sizeof line, file)) return 0;
        remove_newline(line);
        strncpy(name, line, NAME_CAP - 1);
        name[NAME_CAP - 1] = '\0';
        product = get_or_create_product(loaded, id, name);
        product->price = price;
    }

    if (!read_line(line, sizeof line, file) ||
        sscanf(line, "PROMO %d", &loaded->promo.active) != 1) return 0;
    if (loaded->promo.active) {
        if (!read_line(line, sizeof line, file) ||
            sscanf(line, "%15s %d %15s %d", loaded->promo.a, &loaded->promo.threshold,
                   loaded->promo.b, &loaded->promo.percent) != 4) return 0;
    }

    if (!read_line(line, sizeof line, file) ||
        sscanf(line, "TOTALS %d %d %d", &loaded->revenue, &loaded->cogs,
               &loaded->gift_cost) != 3) return 0;
    if (!read_line(line, sizeof line, file) ||
        sscanf(line, "BATCHES %d", &count) != 1) return 0;
    for (i = 0; i < count; ++i) {
        Product *product;
        if (!read_line(line, sizeof line, file) ||
            sscanf(line, "%15s %d %d %d", id, &batch_id, &qty, &unit_cost) != 4) return 0;
        product = find_product(loaded, id);
        if (product == NULL) return 0;   /* A batch must belong to a listed product. */
        /* Keep the saved batch ID; do not take a new one from next_batch_id. */
        append_batch(product, batch_id, qty, unit_cost);
    }
    return 1;
}

void load_store(Store *store, const char *filename)
{
    FILE *file = fopen(filename, "r");
    Store loaded;
    int ok;
    if (file == NULL) {
        puts("ERR FILE_OPEN");
        return;
    }
    /* Build the new store separately so the current one is untouched on failure. */
    store_init(&loaded);
    ok = parse_save(&loaded, file);
    fclose(file);
    if (!ok) {
        store_free(&loaded);
        puts("ERR FILE_OPEN");
        return;
    }
    /* Replace only after the whole file was read; old carts are freed as well. */
    store_free(store);
    *store = loaded;
    puts("OK LOAD");
}
