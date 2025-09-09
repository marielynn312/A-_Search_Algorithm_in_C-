#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdlib.h>

#define MAX_SIDE 4
#define MAX_TILES (MAX_SIDE * MAX_SIDE)
#define HEAP_CAP 200000
#define CLOSED_POW2 18
#define CLOSED_CAP (1u << CLOSED_POW2)
#define NODE_POOL 200000

typedef struct
{
    uint8_t size, tiles[MAX_TILES], blank;
} PuzzleState;

static inline int get_index(int row, int col, int side)
{
    return row * side + col;
} /*Returns the 1D array index for a given 2D row/column position in an n x n board.*/

static void fill_state(PuzzleState *state, uint8_t size, const uint8_t *tiles)
{
    state->size = size;
    size_t total = size * size;
    state->blank = 0;
    for (size_t i = 0; i < total; i++)
    {
        state->tiles[i] = tiles[i];
        if (!tiles[i])
            state->blank = (uint8_t)i;
    }
} /*Initializes a puzzle state from a flat tile array and sets the zero (blank) position.*/

static void create_goal(PuzzleState *goal, uint8_t size)
{
    goal->size = size;
    size_t total = size * size;
    for (size_t i = 0; i + 1 < total; i++)
        goal->tiles[i] = (uint8_t)(i + 1);
    goal->tiles[total - 1] = 0;
    goal->blank = (uint8_t)(total - 1);
} /*Sets the goal state with numbers from 1 to N-1 and a blank at the end.*/

static bool states_match(const PuzzleState *a, const PuzzleState *b)
{
    if (a->size != b->size)
        return false;
    size_t total = a->size * a->size;
    return memcmp(a->tiles, b->tiles, total) == 0;
} /*Checks whether two puzzle states are identical.*/

static void show_state(const PuzzleState *state)
{
    int size = state->size;
    for (int row = 0; row < size; row++)
    {
        for (int col = 0; col < size; col++)
        {
            uint8_t value = state->tiles[get_index(row, col, size)];
            if (value == 0)
                printf("  _");
            else
                printf("%3u", value);
        }
        printf("\n");
    }
} /*Nicely prints the current state of the board to the console.*/

static int count_tile_inversions(const PuzzleState *state)
{
    int total = state->size * state->size, inversions = 0;
    for (int i = 0; i < total; i++)
    {
        if (state->tiles[i] == 0)
            continue;
        for (int j = i + 1; j < total; j++)
            if (state->tiles[j] != 0 && state->tiles[i] > state->tiles[j])
                inversions++;
    }
    return inversions;
} /*Counts the number of inversions in the tile array to help check solvability.*/

static bool check_if_solvable(const PuzzleState *state)
{
    int size = state->size, inv = count_tile_inversions(state);
    if (size % 2 == 1)
        return (inv % 2 == 0);
    int rowFromBottom = size - (state->blank / size);
    return ((rowFromBottom % 2 == 0) && (inv % 2 == 1)) || ((rowFromBottom % 2 == 1) && (inv % 2 == 0));
} /* Determines whether a given puzzle state is solvable based on inversion count and the blank tile position.*/

typedef enum
{
    MISPLACED_TILES = 1,
    MANHATTAN_DISTANCE = 2
} HeuristicType;

static int misplaced_heuristic(const PuzzleState *current, const PuzzleState *goal)
{
    int total = current->size * current->size, score = 0;
    for (int i = 0; i < total; i++)
    {
        uint8_t value = current->tiles[i];
        if (value != 0 && value != goal->tiles[i])
            score++;
    }
    return score;
} /*Counts how many tiles are not in their goal position.*/

static int manhattan_heuristic(const PuzzleState *current, const PuzzleState *goal)
{
    int size = current->size, total = size * size;
    uint8_t row_goal[MAX_TILES], col_goal[MAX_TILES];
    for (int i = 0; i < total; i++)
    {
        uint8_t value = goal->tiles[i];
        row_goal[value] = (uint8_t)(i / size);
        col_goal[value] = (uint8_t)(i % size);
    }
    int score = 0;
    for (int i = 0; i < total; i++)
    {
        uint8_t value = current->tiles[i];
        if (value == 0)
            continue;
        int row = i / size, col = i % size;
        score += abs(row - row_goal[value]) + abs(col - col_goal[value]);
    }
    return score;
} /*Calculates the sum of Manhattan distances of all tiles from their goal positions.*/

static int calculate_heuristic(const PuzzleState *current, const PuzzleState *goal, HeuristicType type)
{
    return (type == MANHATTAN_DISTANCE) ? manhattan_heuristic(current, goal) : misplaced_heuristic(current, goal);
} /*Wrapper to choose between misplaced tile and Manhattan heuristics.*/

static int list_neighbors(const PuzzleState *state, PuzzleState neighbors[4], char directions[4])
{
    int size = state->size, blank_row = state->blank / size, blank_col = state->blank % size, count = 0;
    if (blank_row - 1 >= 0)
    {
        PuzzleState copy = *state;
        int swap_index = get_index(blank_row - 1, blank_col, size);
        uint8_t tmp = copy.tiles[copy.blank];
        copy.tiles[copy.blank] = copy.tiles[swap_index];
        copy.tiles[swap_index] = tmp;
        copy.blank = (uint8_t)swap_index;
        neighbors[count] = copy;
        directions[count++] = 'U';
    }
    if (blank_row + 1 < size)
    {
        PuzzleState copy = *state;
        int swap_index = get_index(blank_row + 1, blank_col, size);
        uint8_t tmp = copy.tiles[copy.blank];
        copy.tiles[copy.blank] = copy.tiles[swap_index];
        copy.tiles[swap_index] = tmp;
        copy.blank = (uint8_t)swap_index;
        neighbors[count] = copy;
        directions[count++] = 'D';
    }
    if (blank_col - 1 >= 0)
    {
        PuzzleState copy = *state;
        int swap_index = get_index(blank_row, blank_col - 1, size);
        uint8_t tmp = copy.tiles[copy.blank];
        copy.tiles[copy.blank] = copy.tiles[swap_index];
        copy.tiles[swap_index] = tmp;
        copy.blank = (uint8_t)swap_index;
        neighbors[count] = copy;
        directions[count++] = 'L';
    }
    if (blank_col + 1 < size)
    {
        PuzzleState copy = *state;
        int swap_index = get_index(blank_row, blank_col + 1, size);
        uint8_t tmp = copy.tiles[copy.blank];
        copy.tiles[copy.blank] = copy.tiles[swap_index];
        copy.tiles[swap_index] = tmp;
        copy.blank = (uint8_t)swap_index;
        neighbors[count] = copy;
        directions[count++] = 'R';
    }
    return count;
} /*Generates all valid moves (U/D/L/R) from the current state by sliding the blank.*/
typedef struct Node
{
    PuzzleState state;
    int g, h, f;
    char move;
    struct Node *parent;
} Node; /*Comparison function for A* nodes based on f and h values.*/

static int compare_nodes(const Node *a, const Node *b)
{
    if (a->f != b->f)
        return a->f < b->f;
    return a->h < b->h;
}

typedef struct
{
    Node **items;
    int size, max_size, capacity;
} MinHeap;

static bool init_heap(MinHeap *heap, int capacity)
{
    heap->items = (Node **)malloc(sizeof(Node *) * capacity);
    if (!heap->items)
        return false;
    heap->size = 0;
    heap->max_size = 0;
    heap->capacity = capacity;
    return true;
} /*Initializes/frees the min-heap used in A*.*/

static void free_heap(MinHeap *heap)
{
    free(heap->items);
    heap->items = NULL;
    heap->size = heap->max_size = heap->capacity = 0;
}

static void swap_nodes(Node **a, Node **b)
{
    Node *temp = *a;
    *a = *b;
    *b = temp;
}

static void sift_up(MinHeap *heap, int index)
{
    while (index > 0)
    {
        int parent = (index - 1) / 2;
        if (compare_nodes(heap->items[index], heap->items[parent]))
        {
            swap_nodes(&heap->items[index], &heap->items[parent]);
            index = parent;
        }
        else
            break;
    }
} /*Maintains heap properties when pushing/popping.*/

static void sift_down(MinHeap *heap, int index)
{
    for (;;)
    {
        int left = 2 * index + 1, right = 2 * index + 2, best = index;
        if (left < heap->size && compare_nodes(heap->items[left], heap->items[best]))
            best = left;
        if (right < heap->size && compare_nodes(heap->items[right], heap->items[best]))
            best = right;
        if (best != index)
        {
            swap_nodes(&heap->items[index], &heap->items[best]);
            index = best;
        }
        else
            break;
    }
}

static bool push_heap(MinHeap *heap, Node *node)
{
    if (heap->size >= heap->capacity)
        return false;
    heap->items[heap->size] = node;
    sift_up(heap, heap->size);
    heap->size++;
    if (heap->size > heap->max_size)
        heap->max_size = heap->size;
    return true;
} /*Adds/removes a node from the min-heap (open list).*/

static Node *pop_heap(MinHeap *heap)
{
    if (!heap->size)
        return NULL;
    Node *top = heap->items[0];
    heap->size--;
    if (heap->size)
    {
        heap->items[0] = heap->items[heap->size];
        sift_down(heap, 0);
    }
    return top;
}

static uint64_t encode_state_key(const PuzzleState *state)
{
    int total = state->size * state->size;
    uint64_t key = 0;
    for (int i = 0; i < total; i++)
        key |= (uint64_t)(state->tiles[i] & 0xF) << (i * 4);
    return key;
} /*Encodes a puzzle state into a 64-bit key for hashing.*/

static inline uint32_t hash64(uint64_t key)
{
    key ^= key >> 33;
    key *= 0xff51afd7ed558ccdULL;
    key ^= key >> 33;
    key *= 0xc4ceb9fe1a85ec53ULL;
    key ^= key >> 33;
    return (uint32_t)key;
} /*Generates a 32-bit hash from a 64-bit key*/

typedef struct
{
    uint64_t *keys;
    int *g_scores;
    uint8_t *used;
} ClosedMap;

static bool init_closed_map(ClosedMap *map)
{
    map->keys = (uint64_t *)calloc(CLOSED_CAP, sizeof(uint64_t));
    map->g_scores = (int *)malloc(CLOSED_CAP * sizeof(int));
    map->used = (uint8_t *)calloc(CLOSED_CAP, sizeof(uint8_t));
    return map->keys && map->g_scores && map->used;
} /*Allocates/frees memory for the closed set.*/

static void free_closed_map(ClosedMap *map)
{
    free(map->keys);
    free(map->g_scores);
    free(map->used);
}

static bool closed_contains_better(ClosedMap *map, uint64_t key, int g)
{
    uint32_t index = hash64(key) & (CLOSED_CAP - 1);
    for (uint32_t probe = 0; probe < CLOSED_CAP; probe++, index = (index + 1) & (CLOSED_CAP - 1))
    {
        if (!map->used[index])
            return false;
        if (map->keys[index] == key)
            return map->g_scores[index] <= g;
    }
    return false;
}

static void update_closed_map(ClosedMap *map, uint64_t key, int g)
{
    uint32_t index = hash64(key) & (CLOSED_CAP - 1);
    for (uint32_t probe = 0; probe < CLOSED_CAP; probe++, index = (index + 1) & (CLOSED_CAP - 1))
    {
        if (!map->used[index])
        {
            map->used[index] = 1;
            map->keys[index] = key;
            map->g_scores[index] = g;
            return;
        }
        if (map->keys[index] == key)
        {
            if (g < map->g_scores[index])
                map->g_scores[index] = g;
            return;
        }
    }
}

typedef struct
{
    Node **storage;
    int count, capacity;
} NodeBank;

static bool init_node_bank(NodeBank *bank, int capacity)
{
    bank->storage = (Node **)malloc(sizeof(Node *) * capacity);
    if (!bank->storage)
        return false;
    bank->count = 0;
    bank->capacity = capacity;
    return true;
} /*Initializes/frees memory for the node pool (used for all created nodes).*/

static Node *create_node(NodeBank *bank)
{
    if (bank->count >= bank->capacity)
        return NULL;
    Node *node = (Node *)malloc(sizeof(Node));
    if (!node)
        return NULL;
    bank->storage[bank->count++] = node;
    return node;
}

static void free_node_bank(NodeBank *bank)
{
    for (int i = 0; i < bank->count; i++)
        free(bank->storage[i]);
    free(bank->storage);
    bank->storage = NULL;
    bank->count = bank->capacity = 0;
}

static void setup_node(Node *node, const PuzzleState *state, Node *parent, char move, int g, const PuzzleState *goal, HeuristicType type)
{
    node->state = *state;
    node->parent = parent;
    node->move = move;
    node->g = g;
    node->h = calculate_heuristic(state, goal, type);
    node->f = node->g + node->h;
} /*Prompts the user to enter an integer within a specific range.*/

typedef struct
{
    bool success;
    Node *end;
    int expanded;
    int max_opened;
} AStarResult;

static AStarResult solve_astar(const PuzzleState *start, const PuzzleState *goal, HeuristicType heuristic, NodeBank *pool)
{
    AStarResult result = {0};
    if (!check_if_solvable(start))
        return result;

    MinHeap open_list;
    if (!init_heap(&open_list, HEAP_CAP))
        return result;

    ClosedMap closed;
    if (!init_closed_map(&closed))
    {
        free_heap(&open_list);
        return result;
    }

    Node *start_node = create_node(pool);
    if (!start_node)
    {
        free_closed_map(&closed);
        free_heap(&open_list);
        return result;
    }

    setup_node(start_node, start, NULL, '-', 0, goal, heuristic);
    push_heap(&open_list, start_node);
    update_closed_map(&closed, encode_state_key(&start_node->state), start_node->g);

    while (open_list.size)
    {
        Node *current = pop_heap(&open_list);
        result.expanded++;

        if (states_match(&current->state, goal))
        {
            result.success = true;
            result.end = current;
            result.max_opened = open_list.max_size;
            free_closed_map(&closed);
            free_heap(&open_list);
            return result;
        }

        PuzzleState neighbors[4];
        char moves[4];
        int count = list_neighbors(&current->state, neighbors, moves);

        for (int i = 0; i < count; i++)
        {
            int new_g = current->g + 1;
            uint64_t key = encode_state_key(&neighbors[i]);
            if (closed_contains_better(&closed, key, new_g))
                continue;

            Node *child = create_node(pool);
            if (!child)
            {
                free_closed_map(&closed);
                free_heap(&open_list);
                return result;
            }

            setup_node(child, &neighbors[i], current, moves[i], new_g, goal, heuristic);
            if (!push_heap(&open_list, child))
            {
                free_closed_map(&closed);
                free_heap(&open_list);
                return result;
            }

            update_closed_map(&closed, key, new_g);
        }
    }

    result.max_opened = open_list.max_size;
    free_closed_map(&closed);
    free_heap(&open_list);
    return result;
}
static int reconstruct_path(Node *end_node, Node *path_out[], int max_len)
{
    int length = 0;
    for (Node *p = end_node; p; p = p->parent)
        length++;
    if (length > max_len)
        length = max_len;
    int i = length - 1;
    for (Node *p = end_node; p && i >= 0; p = p->parent)
        path_out[i--] = p;
    return length;
} /* path required reporting */

static void extract_move_sequence(Node *path[], int length, char *output, int max_len)
{
    int pos = 0;
    for (int i = 1; i < length; i++)
    {
        if (pos + 2 < max_len)
            output[pos++] = path[i]->move;
    }
    if (pos < max_len)
        output[pos] = 0;
}

static void print_solution_steps(Node *path[], int length)
{
    for (int i = 0; i < length; i++)
    {
        Node *node = path[i];
        int PST = 1;
        int GST = (i == length - 1);
        int EXP = 1;
        printf("Step %2d | Move: %c | g=%d h=%d f=%d | Flags: EXP=%d GST=%d PST=%d\n",
               i, (i == 0 ? '-' : node->move), node->g, node->h, node->f, EXP, GST, PST);
        show_state(&node->state);
        printf("\n");
    }
} /* path required reporting */

static int ask_integer(const char *prompt, int min, int max)
{
    int value;
    for (;;)
    {
        printf("%s", prompt);
        if (scanf("%d", &value) == 1 && value >= min && value <= max)
            return value;
        puts("Invalid input.");
        int ch;
        while ((ch = getchar()) != '\n' && ch != EOF)
        {
        }
    }
} /* Prompts the user to enter an integer within a specific range*/

static void ask_puzzle_input(PuzzleState *state, int size)
{
    int seen[32] = {0};
    printf("Enter %d numbers for %dx%d (0 is blank).\n", size * size, size, size);
    for (int row = 0; row < size; row++)
    {
        for (int col = 0; col < size; col++)
        {
            int val;
            for (;;)
            {
                printf("Cell (%d,%d): ", row, col);
                if (scanf("%d", &val) == 1 && val >= 0 && val <= (size * size - 1) && !seen[val])
                {
                    seen[val] = 1;
                    break;
                }
                puts("Invalid/duplicate. Try again.");
                int ch;
                while ((ch = getchar()) != '\n' && ch != EOF)
                {
                }
            }
            state->tiles[get_index(row, col, size)] = (uint8_t)val;
            if (val == 0)
                state->blank = (uint8_t)get_index(row, col, size);
        }
    }
    state->size = (uint8_t)size;
} /*Prompts the user to input the puzzle board values*/

int main(void)
{
    int board_size = ask_integer("Board size (3 or 4): ", 3, 4);
    int heuristic_choice = ask_integer("Heuristic (1=Misplaced, 2=Manhattan): ", 1, 2);
    HeuristicType heuristic = (heuristic_choice == 2) ? MANHATTAN_DISTANCE : MISPLACED_TILES;

    PuzzleState start, goal;
    ask_puzzle_input(&start, board_size);
    create_goal(&goal, board_size);

    printf("\nInitial:\n");
    show_state(&start);
    printf("\nGoal:\n");
    show_state(&goal);

    if (!check_if_solvable(&start))
    {
        puts("\nThis initial state is NOT solvable.");
        return 0;
    }

    NodeBank node_bank;
    if (!init_node_bank(&node_bank, NODE_POOL))
    {
        puts("Memory error: node bank");
        return 1;
    }

    AStarResult result = solve_astar(&start, &goal, heuristic, &node_bank);
    if (!result.success)
    {
        puts("\nNo solution found (or memory limit reached).");
        free_node_bank(&node_bank);
        return 0;
    }

    Node *solution_path[16384];
    int path_len = reconstruct_path(result.end, solution_path, 16384);
    char move_seq[16384];
    extract_move_sequence(solution_path, path_len, move_seq, sizeof(move_seq));

    printf("\n=== A* Solution Report ===\n");
    printf("Heuristic       : %s\n", (heuristic == MANHATTAN_DISTANCE ? "Manhattan" : "Misplaced Tiles"));
    printf("Moves (count)   : %d\n", path_len - 1);
    printf("Move sequence   : %s\n", move_seq);
    printf("Nodes expanded  : %d\n", result.expanded);
    printf("Max open size   : %d\n", result.max_opened);

    printf("\n--- Path states (g,h,f) with flags (EXP/GST/PST) ---\n");
    print_solution_steps(solution_path, path_len);

    free_node_bank(&node_bank);
    return 0;
}
