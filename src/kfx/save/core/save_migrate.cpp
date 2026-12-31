/******************************************************************************/
/** @file save_migrate.cpp
 *     Migrations for changes of meaning that name matching can't express.
 */
/******************************************************************************/
#include "pre_inc.h"
#include "game_legacy.h"
#include "post_inc.h"

#include "save_migrate.h"

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <iterator>
#include <vector>

/** How many users the file saved: the length of its Game.user_states (4 before the team's #5616, 8 since).
 *  Without the file's schema (the unit tests) every user is taken as saved. */
static int file_user_count(const struct SaveLoadCtx *context)
{
    const struct SaveFileSchema *schema = (context->decoder != nullptr) ? context->decoder->schema : nullptr;
    if (schema == nullptr)
        return MAX_NET_USERS;
    for (uint32_t index = 0; index < schema->struct_count; index++)
    {
        const struct SaveFileStruct *file_struct = &schema->structs[index];
        if ((file_struct->name == nullptr) || (strcmp(file_struct->name, "Game") != 0))
            continue;
        for (uint32_t field = 0; field < file_struct->field_count; field++)
        {
            const struct SaveFileField *file_field = &file_struct->fields[field];
            if ((file_field->name != nullptr) && (strcmp(file_field->name, "user_states") == 0) && (file_field->dim_count >= 1))
                return std::min<int>(static_cast<int>(file_field->dims[0]), MAX_NET_USERS);
        }
    }
    return MAX_NET_USERS;
}

/** Format 1.10 (the team's #5581) moved the hand from the keeper (Dungeon) to each player (UserState), and
 *  Dungeon's list became a queue of things to drop at the heart, one per turn. In an older save that list is
 *  still the hand: give it to the keeper's primary user (the lowest user index playing that keeper, the rule
 *  of get_player_primary_user), so a load keeps what was held instead of dropping it at the heart. A keeper
 *  no user plays (a computer) keeps its list. Edits this edition's own tree: the team ships no migration. */
static int migrate_hand_to_user(struct SaveLoadCtx *context)
{
    struct Game *state = static_cast<struct Game *>(context->state);
    static_assert(sizeof(state->dungeon[0].things_in_hand) == sizeof(state->user_states[0].things_in_hand),
        "the keeper's list and the user's hand must hold the same number of things");
    for (int keeper = 0; keeper < DUNGEONS_COUNT; keeper++)
    {
        struct Dungeon *dungeon = &state->dungeon[keeper];
        if (dungeon->num_things_in_hand == 0)
            continue;
        // Only the users the file saved: the others are zeroed here, player 0 until the migration below.
        for (int user = 0; user < file_user_count(context); user++)
        {
            struct UserState *user_state = &state->user_states[user];
            if (user_state->player_id != keeper)
                continue;
            if (user_state->num_things_in_hand == 0)
            {
                memcpy(user_state->things_in_hand, dungeon->things_in_hand, sizeof(user_state->things_in_hand));
                user_state->num_things_in_hand = std::min<int>(dungeon->num_things_in_hand, MAX_THINGS_IN_HAND);
                memset(dungeon->things_in_hand, 0, sizeof(dungeon->things_in_hand));
                dungeon->num_things_in_hand = 0;
            }
            break;
        }
    }
    return 0;
}

/** The team's #5616 (format 1.12) raised MAX_NET_USERS from 4 to 8. An older save holds 4 UserStates and the
 *  loader leaves the rest zeroed: player_id 0, so user_present() counts them as four more users of the red
 *  keeper (a name row each on the HUD, a cursor each, and every loop over the present users). A user the
 *  file did not save is nobody, as player_data.c clears an unused one. Edits this edition's own tree. */
static int migrate_users_the_file_lacks(struct SaveLoadCtx *context)
{
    struct Game *state = static_cast<struct Game *>(context->state);
    for (int user = file_user_count(context); user < MAX_NET_USERS; user++)
    {
        memset(&state->user_states[user], 0, sizeof(state->user_states[user]));
        state->user_states[user].player_id = PLAYER_NONE;
        state->user_states[user].reconnect_player_id = PLAYER_NONE;
    }
    return 0;
}

/** Whether the file's schema has struct_name but no field_name in it. False when there is no schema. */
static bool file_struct_lacks_field(const struct SaveLoadCtx *context, const char *struct_name, const char *field_name)
{
    const struct SaveFileSchema *schema = (context->decoder != nullptr) ? context->decoder->schema : nullptr;
    if (schema == nullptr)
        return false;
    for (uint32_t index = 0; index < schema->struct_count; index++)
    {
        const struct SaveFileStruct *file_struct = &schema->structs[index];
        if ((file_struct->name == nullptr) || (strcmp(file_struct->name, struct_name) != 0))
            continue;
        for (uint32_t field = 0; field < file_struct->field_count; field++)
        {
            const struct SaveFileField *file_field = &file_struct->fields[field];
            if ((file_field->name != nullptr) && (strcmp(file_field->name, field_name) == 0))
                return false;
        }
        return true;
    }
    return false;
}

void save_campaign_flags_from_overlap(struct IntralevelData *ilvl)
{
    static_assert(offsetof(struct IntralevelData, next_level)
        == offsetof(struct IntralevelData, campaign_flags) + sizeof(ilvl->campaign_flags),
        "next_level must follow campaign_flags, as it did in the builds that wrote over it");
    static_assert(sizeof(ilvl->next_level) + sizeof(ilvl->ensign_overrides) >= sizeof(ilvl->campaign_flags_more),
        "the flags of players 5 to 8 lay over next_level and the ensign overrides");
    memcpy(ilvl->campaign_flags_more, reinterpret_cast<const unsigned char *>(ilvl) + offsetof(struct IntralevelData, next_level),
        sizeof(ilvl->campaign_flags_more));
}

/* Not a change of format: the builds that saved no campaign_flags_more wrote the flags of players 5 to 8
   over next_level and the ensign overrides, whatever their minor. Hence the check of the file's fields. */
static int migrate_campaign_flags_more(struct SaveLoadCtx *context)
{
    if (file_struct_lacks_field(context, "IntralevelData", "campaign_flags_more"))
        save_campaign_flags_from_overlap(static_cast<struct IntralevelData *>(context->state));
    return 0;
}

// NOLINTNEXTLINE(modernize-avoid-c-arrays)
static const struct SaveMigration save_migrations[] = {
    { "Game", 9, "the hand moves from the keeper to its user", migrate_hand_to_user },
    { "Game", 12, "users the file did not save are nobody", migrate_users_the_file_lacks },
    { "IntralevelData", UINT16_MAX, "players 5 to 8 keep the campaign flags older builds wrote over next_level",
        migrate_campaign_flags_more },
    { nullptr, 0, nullptr, nullptr }
};

uint32_t save_migration_count(void)
{
    return static_cast<uint32_t>(std::size(save_migrations)) - 1;   // the last entry only keeps the table from being empty
}

const struct SaveMigration *save_migration_get(uint32_t index)
{
    // cppcheck-suppress unsignedLessThanZero
    return (index < save_migration_count()) ? &save_migrations[index] : nullptr;
}

enum SaveResult save_migrations_run_table(struct SaveLoadCtx *context, const char *struct_name,
    const struct SaveMigration *table, uint32_t count, struct SaveError *err)
{
    // The migrations of this struct that the file's minor still needs, oldest first.
    std::vector<const SaveMigration *> todo;
    for (uint32_t index = 0; index < count; index++)
    {
        if ((strcmp(table[index].struct_name, struct_name) == 0) && (table[index].from_minor >= context->file_minor))
            todo.push_back(&table[index]);
    }
    std::stable_sort(todo.begin(), todo.end(),
        [](const SaveMigration *left, const SaveMigration *right) { return left->from_minor < right->from_minor; });
    const auto failed = std::find_if(todo.begin(), todo.end(), [context](const SaveMigration *migration) {
        return migration->migrate(context) != 0;
    });
    if (failed != todo.end())
        return save_fail(err, SVR_Unsupported, "migration %s failed", (*failed)->name);
    return SVR_Ok;
}

enum SaveResult save_migrations_run(struct SaveLoadCtx *context, const char *struct_name, struct SaveError *err)
{
    return save_migrations_run_table(context, struct_name, save_migrations, save_migration_count(), err);
}
