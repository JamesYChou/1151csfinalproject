#ifndef STORE_H
#define STORE_H

#include <stddef.h>

#define ID_CAP 16
#define NAME_CAP 32
#define LINE_CAP 256

/* Business rules are named here so they are easy to explain and change. */
#define GIFT_THRESHOLD 1000
#define FULL_PERCENT 100
#define ROUND_HALF 50
#define NO_PRICE (-1)

/* Each product owns a FIFO linked list of batches. */
typedef struct Batch {
    int id;
    int qty;
    int unit_cost;
    struct Batch *next;
} Batch;

typedef struct Product {
    char id[ID_CAP];
    char name[NAME_CAP];
    int price;                 /* -1 means not priced yet. */
    Batch *head;
    Batch *tail;
    struct Product *next;       /* Catalog is sorted by ASCII ID. */
} Product;

typedef struct CartItem {
    Product *product;           /* Borrowed pointer; the cart does not own it. */
    int qty;
    struct CartItem *next;      /* Items are sorted by product ID. */
} CartItem;

typedef struct Cart {
    char id[ID_CAP];
    CartItem *items;
    struct Cart *next;
} Cart;

typedef struct Promotion {
    int active;
    char a[ID_CAP];
    char b[ID_CAP];
    int threshold;
    int percent;
} Promotion;

typedef struct Store {
    Product *products;
    Cart *carts;
    Promotion promo;
    int next_batch_id;
    int revenue;
    int cogs;
    int gift_cost;
} Store;

/* Catalog, memory management and FIFO operations: store.c */
void *checked_malloc(size_t size);
void store_init(Store *store);
void store_free(Store *store);
Product *find_product(const Store *store, const char *id);
Product *get_or_create_product(Store *store, const char *id, const char *name);
void append_batch(Product *product, int id, int qty, int unit_cost);
int product_stock(const Product *product);
int product_value(const Product *product);
int take_fifo(Product *product, int qty);
void set_price(Store *store, const char *id, int price);
void query_product(const Store *store, const char *id);
void print_report(const Store *store);

/* Carts, promotions and checkout: cart.c */
void free_carts(Store *store);
void create_cart(Store *store, const char *id);
void add_to_cart(Store *store, const char *cid, const char *pid, int qty);
void set_promotion(Store *store, const char *a, int n, const char *b, int percent);
void checkout(Store *store, const char *cid);

/* Text files: persistence.c */
void import_stock(Store *store, const char *filename);
void save_store(const Store *store, const char *filename);
void load_store(Store *store, const char *filename);

#endif
