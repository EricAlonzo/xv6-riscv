#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <signal.h>
#include <pthread.h>
#include <semaphore.h>
#include <time.h>
#include <stdbool.h>
#include <errno.h>

#define NUM_INGREDIENTS 9
#define NUM_SUPPLIERS 9
#define NUM_ENTHUSIASTS 18

#define INITIAL_POUCHES 4 
#define MIN_RECIPES 15
#define MAX_RECIPES 25
#define MIN_RESTOCK 1
#define MAX_RESTOCK 10

#define NUM_TEA_TYPES 3
#define NUM_EXTRA_TYPES 6

#define MIN_TEA_LEAVES 1
#define MAX_TEA_LEAVES 2

#define MIN_EXTRAS 1
#define MAX_EXTRAS 4

#define MAX_RECIPE_SIZE 6

#define RED "\033[0;31m"
#define GREEN "\033[0;92m"
#define RESET "\033[0m"

//Store ingredient names
const char *ingredient_names[NUM_INGREDIENTS] = {
	"white tea leaf",
	"green tea leaf",
	"oolong",
	"chamomile",
	"peppermint oil",
	"hibiscus",
	"puffed rice",
	"spice",
	"dried berries",
};

//Track available ingredients
int pouches[NUM_INGREDIENTS];
//Prevent Race Conditions
pthread_mutex_t ingredient_mutex[NUM_INGREDIENTS];
//Wake supp,iers when restocking is needed
sem_t supplier_sem[NUM_INGREDIENTS];
//Allow ethusiasts to wait for available pouches
sem_t ingredient_sem[NUM_INGREDIENTS];
//Prevent duplicate restox`cks
bool restock_requested[NUM_INGREDIENTS];
//Stores supplier/enthusiasts thread handles
pthread_t suppliers[NUM_SUPPLIERS];
pthread_t enthusiasts[NUM_ENTHUSIASTS];
//Identifies each supplier and enthusiast
int supplier_ids[NUM_SUPPLIERS];
int enthusiast_ids[NUM_ENTHUSIASTS];
//Stores each supplier restock
int restock_amount[NUM_SUPPLIERS];
//Allow each supplier to terminate safely
bool shutdown_requested[NUM_SUPPLIERS];
//Serializes enthusiast requests for the same ingredient
pthread_mutex_t procurement_mutex[NUM_INGREDIENTS];
//Prevent overlapping
pthread_mutex_t print_mutex;

int recipe_counts[NUM_ENTHUSIASTS];
unsigned int enthusiast_seeds[NUM_ENTHUSIASTS];
//Stores the indices of the selected ingredients and the total number 
//of ingredients

typedef struct
{
    int ingredients[MAX_RECIPE_SIZE];
    int count;
} Recipe;

void initialize_resources(void)
{
    srand(time(NULL));
    pthread_mutex_init(&print_mutex, NULL);

    for (int i = 0; i < NUM_INGREDIENTS; i++)
    {
        pouches[i] = INITIAL_POUCHES;

        pthread_mutex_init(&ingredient_mutex[i], NULL);
	pthread_mutex_init(&procurement_mutex[i], NULL);
//Supplier is initially asleep
//4 pouches are initially available
        sem_init(&supplier_sem[i], 0, 0);
        sem_init(&ingredient_sem[i], 0, INITIAL_POUCHES);

        restock_requested[i] = false;
        shutdown_requested[i] = false;

        supplier_ids[i] = i;
// 1 + rand() % 10
// Random integer 1-10 for each supplier
        restock_amount[i] =
            MIN_RESTOCK + rand() %
            (MAX_RESTOCK - MIN_RESTOCK + 1);
    }

    for (int i = 0; i < NUM_ENTHUSIASTS; i++){
    enthusiast_ids[i] = i + 1;

    recipe_counts[i] = MIN_RECIPES +
        rand() % (MAX_RECIPES - MIN_RECIPES + 1);

    enthusiast_seeds[i] = (unsigned int)rand();
    }
}
void wait_semaphore(sem_t *sem);

void *supplier_thread(void *arg)
{
    int id = *(int *)arg;

    printf(RED
           "Supplier of %s initialized with %d pouches\n"
           RESET,
           ingredient_names[id],
           INITIAL_POUCHES);

    while (true)
    {
        // Sleep until an enthusiast requests a restock.
        wait_semaphore(&supplier_sem[id]);

        // Protect the shared ingredient counter.
        pthread_mutex_lock(&ingredient_mutex[id]);

        // Check whether the program is terminating.
        if (shutdown_requested[id])
        {
            pthread_mutex_unlock(&ingredient_mutex[id]);
            break;
        }

        if (pouches[id] == 0)
        {
            printf(RED
                   "Supplier of %s woke up to restock\n"
                   RESET,
                   ingredient_names[id]);

            int amount = restock_amount[id];

            pouches[id] += amount;

            printf(RED
                   "Supplier added %d %s pouches "
                   "to the table (now %d)\n"
                   RESET,
                   amount,
                   ingredient_names[id],
                   pouches[id]);

            // Make the new pouches available.
	    // If 6 pouches added, require 6 permits
            for (int i = 0; i < amount; i++)
            {
                sem_post(&ingredient_sem[id]);
            }
        }

        restock_requested[id] = false;

        pthread_mutex_unlock(&ingredient_mutex[id]);
    }

    return NULL;
}

Recipe generate_recipe(unsigned int *seed)
{
    Recipe recipe;
    recipe.count = 0;

    bool selected[NUM_INGREDIENTS] = {false};

    int num_teas = MIN_TEA_LEAVES +
        rand_r(seed) %
        (MAX_TEA_LEAVES - MIN_TEA_LEAVES + 1);

    int num_extras = MIN_EXTRAS +
        rand_r(seed) %
        (MAX_EXTRAS - MIN_EXTRAS + 1);

    // Select tea leaves.
    for (int i = 0; i < num_teas; i++)
    {
        int ingredient;

        do
        {
            ingredient = rand_r(seed) % NUM_TEA_TYPES;
        }
        while (selected[ingredient]);

        selected[ingredient] = true;

        recipe.ingredients[recipe.count] = ingredient;
        recipe.count++;
    }
    // Select additional ingredients.
    for (int i = 0; i < num_extras; i++)
    {
        int ingredient;

        do
        {
            ingredient = NUM_TEA_TYPES +
                rand_r(seed) % NUM_EXTRA_TYPES;
        }
        while (selected[ingredient]);

        selected[ingredient] = true;

        recipe.ingredients[recipe.count] = ingredient;
        recipe.count++;
    }

    return recipe;
}

void print_recipe(int id, int current,
                  int total, Recipe recipe)
{
    pthread_mutex_lock(&print_mutex);
    flockfile(stdout);

    printf(GREEN "Enthusiast %d recipe %d/%d: ",
           id, current, total);

    for (int i = 0; i < recipe.count; i++)
    {
        printf("%s",
               ingredient_names[recipe.ingredients[i]]);

        if (i < recipe.count - 1)
        {
            printf(", ");
        }
    }

    printf(RESET "\n");

    funlockfile(stdout);
    pthread_mutex_unlock(&print_mutex);
}

void wait_semaphore(sem_t *sem)
{
    int result;

    do
    {
        result = sem_wait(sem);
    }
    while (result == -1 && errno == EINTR);

    if (result == -1)
    {
        perror("sem_wait");
        exit(EXIT_FAILURE);
    }
}

void take_ingredient(int enthusiast_id, int ingredient)
{
    pthread_mutex_lock(&procurement_mutex[ingredient]);

    pthread_mutex_lock(&ingredient_mutex[ingredient]);

    if (pouches[ingredient] == 0)
    {
        printf(GREEN
               "Enthusiast %d waiting for %s\n"
               RESET,
               enthusiast_id,
               ingredient_names[ingredient]);

        if (!restock_requested[ingredient])
        {
            restock_requested[ingredient] = true;

            sem_post(&supplier_sem[ingredient]);
        }
    }

    pthread_mutex_unlock(&ingredient_mutex[ingredient]);

    // Wait until a pouch is available.
    wait_semaphore(&ingredient_sem[ingredient]);

    pthread_mutex_lock(&ingredient_mutex[ingredient]);

    pouches[ingredient]--;

    printf(GREEN
           "Enthusiast %d took %s (%d remaining)\n"
           RESET,
           enthusiast_id,
           ingredient_names[ingredient],
           pouches[ingredient]);

    pthread_mutex_unlock(&ingredient_mutex[ingredient]);

    pthread_mutex_unlock(&procurement_mutex[ingredient]);
}
void *enthusiast_thread(void *arg)
{
    int id = *(int *)arg;

    int total_recipes = recipe_counts[id - 1];

    unsigned int seed = enthusiast_seeds[id - 1];

    for (int current = 1;
         current <= total_recipes;
         current++)
    {
        // Generate a random recipe.
        Recipe recipe = generate_recipe(&seed);

        // Display the selected ingredients.
        print_recipe(id, current, total_recipes, recipe);

        // Collect all required ingredients.
        for (int i = 0; i < recipe.count; i++)
        {
            take_ingredient(id, recipe.ingredients[i]);
        }

        // Announce that the tea is prepared.
        printf(GREEN
               "Enthusiast %d prepared tea %d/%d\n"
               RESET,
               id, current, total_recipes);

        // Sleep briefly before preparing another tea.
        usleep(rand_r(&seed) % 5000);
    }

    printf(GREEN
           "Enthusiast %d is done!\n"
           RESET, id);

    return NULL;
}
void stop_suppliers(void)
{
    for (int i = 0; i < NUM_SUPPLIERS; i++)
    {
        pthread_mutex_lock(&ingredient_mutex[i]);

        shutdown_requested[i] = true;

        pthread_mutex_unlock(&ingredient_mutex[i]);

        sem_post(&supplier_sem[i]);
    }
}
void cleanup_resources(void)
{
    for (int i = 0; i < NUM_INGREDIENTS; i++)
    {
        pthread_mutex_destroy(&ingredient_mutex[i]);

        pthread_mutex_destroy(&procurement_mutex[i]);

        sem_destroy(&supplier_sem[i]);

        sem_destroy(&ingredient_sem[i]);
    }

    pthread_mutex_destroy(&print_mutex);
}
int main(void)
{
    printf("CS 370 Project 5 - Tea Enthusiast Problem "
           "- Solved by Eric Alonzo\n\n");

    initialize_resources();

    // Create supplier threads.
    for (int i = 0; i < NUM_SUPPLIERS; i++)
    {
        if (pthread_create(&suppliers[i], NULL,
                           supplier_thread,
                           &supplier_ids[i]) != 0)
        {
            fprintf(stderr,
                    "Failed to create supplier %d\n", i);

            exit(EXIT_FAILURE);
        }
    }

    // Create enthusiast threads.
    for (int i = 0; i < NUM_ENTHUSIASTS; i++)
    {
        if (pthread_create(&enthusiasts[i], NULL,
                           enthusiast_thread,
                           &enthusiast_ids[i]) != 0)
        {
            fprintf(stderr,
                    "Failed to create enthusiast %d\n", i + 1);

            exit(EXIT_FAILURE);
        }
    }

    // Wait for all enthusiasts to finish.
    for (int i = 0; i < NUM_ENTHUSIASTS; i++)
    {
        pthread_join(enthusiasts[i], NULL);
    }

    printf("\nAll enthusiasts are done!\n");

    // Request supplier termination.
    stop_suppliers();

    // Wait for all suppliers to terminate.
    for (int i = 0; i < NUM_SUPPLIERS; i++)
    {
        pthread_join(suppliers[i], NULL);
    }

    // Release synchronization resources.
    cleanup_resources();

    return EXIT_SUCCESS;
}

