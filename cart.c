#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "store.h"

static Cart *find_cart(const Store *store, const char *id)
{
    Cart *cart;
    for (cart = store->carts; cart != NULL; cart = cart->next) {
        if (strcmp(cart->id, id) == 0) return cart;
    }
    return NULL;
}

static void close_cart(Store *store, Cart *cart)
{
    Cart **link = &store->carts;
    while (*link != cart) link = &(*link)->next;
    *link = cart->next;
    while (cart->items != NULL) {
        CartItem *item = cart->items;
        cart->items = item->next;
        free(item);
    }
    free(cart);
}

void free_carts(Store *store)
{
    while (store->carts != NULL) close_cart(store, store->carts);
}

void create_cart(Store *store, const char *id)
{
    Cart *cart = checked_malloc(sizeof *cart);
    /* Keep copies safe even if a caller supplies an overlong ID. */
    strncpy(cart->id, id, ID_CAP - 1);
    cart->id[ID_CAP - 1] = '\0';
    cart->items = NULL;
    cart->next = store->carts;
    store->carts = cart;
    printf("OK CART %s\n", id);
}

void add_to_cart(Store *store, const char *cid, const char *pid, int qty)
{
    Cart *cart = find_cart(store, cid);
    Product *product;
    CartItem **link;
    CartItem *item;
    /* This order is required even if both IDs are unknown. */
    if (cart == NULL) {
        puts("ERR NO_CART");
        return;
    }
    product = find_product(store, pid);
    if (product == NULL) {
        puts("ERR NO_PRODUCT");
        return;
    }
    link = &cart->items;
    while (*link != NULL && strcmp((*link)->product->id, pid) < 0) {
        link = &(*link)->next;
    }
    if (*link != NULL && strcmp((*link)->product->id, pid) == 0) {
        item = *link;
        item->qty += qty;
    } else {
        item = checked_malloc(sizeof *item);
        item->product = product;
        item->qty = qty;
        item->next = *link;
        *link = item;
    }
    /* ADD neither checks nor reserves inventory. */
    printf("OK ADD %s %s %d\n", cid, pid, item->qty);
}

void set_promotion(Store *store, const char *a, int n, const char *b, int percent)
{
    store->promo.active = 1;
    strncpy(store->promo.a, a, ID_CAP - 1);
    store->promo.a[ID_CAP - 1] = '\0';
    strncpy(store->promo.b, b, ID_CAP - 1);
    store->promo.b[ID_CAP - 1] = '\0';
    store->promo.threshold = n;
    store->promo.percent = percent;
    puts("OK PROMO");
}

static int promotion_applies(const Store *store, const Cart *cart)
{
    const CartItem *item;
    if (!store->promo.active) return 0;
    for (item = cart->items; item != NULL; item = item->next) {
        if (strcmp(item->product->id, store->promo.a) == 0) {
            return item->qty >= store->promo.threshold;
        }
    }
    return 0;
}

static Product *choose_gift(const Store *store)
{
    Product *product, *best = NULL;
    for (product = store->products; product != NULL; product = product->next) {
        if (product->price == NO_PRICE || product->head == NULL) continue;
        if (best == NULL ||
            product->price - product->head->unit_cost < best->price - best->head->unit_cost) {
            best = product;
        }
        /* The catalog is already sorted: on a tie keep the earlier ID. */
    }
    return best;
}

void checkout(Store *store, const char *cid)
{
    Cart *cart = find_cart(store, cid);
    CartItem *item;
    int total = 0, cost = 0, gift_cost = 0;
    int discounted, gifts_due, gifts_given;
    if (cart == NULL) {
        puts("ERR NO_CART");
        return;
    }

    /* Validate EVERY item before printing a receipt or taking ANY stock. */
    for (item = cart->items; item != NULL; item = item->next) {
        Product *product = item->product;
        if (product->price == NO_PRICE) {
            puts("ERR NO_PRICE");
            close_cart(store, cart);
            return;
        }
        if (product_stock(product) < item->qty) {
            printf("ERR INSUFFICIENT %s\n", product->id);
            close_cart(store, cart);
            return;
        }
    }

    discounted = promotion_applies(store, cart);
    printf("RECEIPT %s\n", cid);
    for (item = cart->items; item != NULL; item = item->next) {
        Product *product = item->product;
        int percent = FULL_PERCENT;
        int subtotal;
        if (discounted && strcmp(product->id, store->promo.b) == 0) {
            percent = store->promo.percent;
        }
        /* Round the whole line once, using integer arithmetic. */
        subtotal = (product->price * item->qty * percent + ROUND_HALF) / FULL_PERCENT;
        printf("  %s x%d @%d", product->id, item->qty, product->price);
        if (percent != FULL_PERCENT) printf(" *%d%%", percent);
        printf(" = %d\n", subtotal);
        total += subtotal;
    }
    for (item = cart->items; item != NULL; item = item->next) {
        cost += take_fifo(item->product, item->qty);
    }
    printf("TOTAL %d\nCOST %d\n", total, cost);

    gifts_due = total / GIFT_THRESHOLD;
    for (gifts_given = 0; gifts_given < gifts_due; ++gifts_given) {
        Product *gift = choose_gift(store);
        int unit_cost;
        if (gift == NULL) break;
        unit_cost = take_fifo(gift, 1);
        printf("GIFT %s @%d\n", gift->id, unit_cost);
        gift_cost += unit_cost;
    }
    if (gifts_given == 0) puts("GIFT none");
    if (gifts_given < gifts_due) printf("GIFT_SHORT %d\n", gifts_due - gifts_given);

    printf("PROFIT %d\n", total - cost - gift_cost);
    store->revenue += total;
    store->cogs += cost;
    store->gift_cost += gift_cost;
    close_cart(store, cart);
}
