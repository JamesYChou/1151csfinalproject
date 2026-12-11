#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "store.h"

void *checked_malloc(size_t size)
{
    void *memory = malloc(size);
    if (memory == NULL) exit(EXIT_FAILURE);
    return memory;
}

void store_init(Store *store)
{
    Store empty = {0};
    *store = empty;
    store->next_batch_id = 1;
}

void store_free(Store *store)
{
    Product *product;
    /* Cart items refer to products, so destroy carts first. */
    free_carts(store);
    while (store->products != NULL) {
        product = store->products;
        store->products = product->next;
        while (product->head != NULL) {
            Batch *batch = product->head;
            product->head = batch->next;
            free(batch);
        }
        free(product);
    }
    store_init(store);
}

Product *find_product(const Store *store, const char *id)
{
    Product *product;
    for (product = store->products; product != NULL; product = product->next) {
        if (strcmp(product->id, id) == 0) return product;
    }
    return NULL;
}

Product *get_or_create_product(Store *store, const char *id, const char *name)
{
    Product **link = &store->products;
    Product *product;
    /* link points to the pointer that will lead to the inserted node. */
    while (*link != NULL && strcmp((*link)->id, id) < 0) {
        link = &(*link)->next;
    }
    if (*link != NULL && strcmp((*link)->id, id) == 0) return *link;

    product = checked_malloc(sizeof *product);
    /* Bound external strings and always leave room for the terminator. */
    strncpy(product->id, id, ID_CAP - 1);
    product->id[ID_CAP - 1] = '\0';
    strncpy(product->name, name, NAME_CAP - 1);
    product->name[NAME_CAP - 1] = '\0';
    product->price = NO_PRICE;
    product->head = NULL;
    product->tail = NULL;
    product->next = *link;
    *link = product;
    return product;
}

void append_batch(Product *product, int id, int qty, int unit_cost)
{
    Batch *batch = checked_malloc(sizeof *batch);
    batch->id = id;
    batch->qty = qty;
    batch->unit_cost = unit_cost;
    batch->next = NULL;
    if (product->tail == NULL) product->head = batch;
    else product->tail->next = batch;
    product->tail = batch;
}

int product_stock(const Product *product)
{
    int stock = 0;
    const Batch *batch;
    for (batch = product->head; batch != NULL; batch = batch->next) {
        stock += batch->qty;
    }
    return stock;
}

int product_value(const Product *product)
{
    int value = 0;
    const Batch *batch;
    for (batch = product->head; batch != NULL; batch = batch->next) {
        value += batch->qty * batch->unit_cost;
    }
    return value;
}

/* Caller first guarantees that enough stock is available. Returns its cost. */
int take_fifo(Product *product, int qty)
{
    int cost = 0;
    while (qty > 0) {
        Batch *batch = product->head;
        int taken;
        assert(batch != NULL);  /* Internal precondition: stock was checked. */
        taken = qty < batch->qty ? qty : batch->qty;
        cost += taken * batch->unit_cost;
        batch->qty -= taken;
        qty -= taken;
        if (batch->qty == 0) {
            product->head = batch->next;
            if (product->head == NULL) product->tail = NULL;
            free(batch);
        }
    }
    return cost;
}

void set_price(Store *store, const char *id, int price)
{
    Product *product = find_product(store, id);
    if (product == NULL) {
        puts("ERR NO_PRODUCT");
        return;
    }
    product->price = price;
    printf("OK PRICE %s %d\n", id, price);
}

void query_product(const Store *store, const char *id)
{
    const Product *product = find_product(store, id);
    const Batch *batch;
    if (product == NULL) {
        puts("ERR NO_PRODUCT");
        return;
    }
    printf("QUERY %s %s price=", product->id, product->name);
    if (product->price == NO_PRICE) printf("none");
    else printf("%d", product->price);
    printf(" stock=%d\n", product_stock(product));
    for (batch = product->head; batch != NULL; batch = batch->next) {
        printf("  #%d qty=%d cost=%d\n", batch->id, batch->qty, batch->unit_cost);
    }
}

void print_report(const Store *store)
{
    const Product *product;
    puts("REPORT");
    for (product = store->products; product != NULL; product = product->next) {
        int stock = product_stock(product);
        if (stock > 0) {
            printf("  %s stock=%d value=%d\n", product->id, stock, product_value(product));
        }
    }
    printf("REVENUE %d\nCOGS %d\nGIFTCOST %d\nPROFIT %d\n",
           store->revenue, store->cogs, store->gift_cost,
           store->revenue - store->cogs - store->gift_cost);
}
