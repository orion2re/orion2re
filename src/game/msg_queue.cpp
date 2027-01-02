#include "pch.h"

namespace MSG_QUEUE {
    template<class Message>
    static int16_t Lowest(const Message* messages, int16_t count) {
        if (messages == nullptr || count <= 0) {
            return -1;
        }

        int16_t lowest_priority_idx = 0;
        for (int16_t idx = 1; idx < count; ++idx) {
            if (messages[idx].priority < messages[lowest_priority_idx].priority) {
                lowest_priority_idx = idx;
            }
        }

        return lowest_priority_idx;
    }

    int16_t Lowest_Priority_Index(const s_MSG* messages, int16_t count) {
        return Lowest(messages, count);
    }

    template<class Message>
    static void Add_To_Queue(Message* messages, int16_t capacity, uint8_t* count, const Message& message) {
        if (messages == nullptr || count == nullptr || capacity <= 0) {
            return;
        }

        if (*count > capacity) {
            *count = static_cast<uint8_t>(capacity);
        }

        if (*count < capacity) {
            messages[*count] = message;
            ++*count;
            return;
        }

        const int16_t lowest_priority_idx = Lowest(messages, *count);
        if (lowest_priority_idx >= 0 && message.priority > messages[lowest_priority_idx].priority) {
            messages[lowest_priority_idx] = message;
        }
    }
    void Add(s_MSG* messages, int16_t capacity, uint8_t* count, s_MSG message) {
        Add_To_Queue(messages, capacity, count, message);
    }

    void Add(s_message* messages, int16_t capacity, uint8_t* count, const s_message& message) {
        Add_To_Queue(messages, capacity, count, message);
    }

    void Add(game::s_game_state& state, game::id_player recipient, const s_MSG& message) {
        const auto player = recipient.id;
        if (player >= MAX_PLAYERS) return;
        const int16_t first = state.first_message[player];
        if (first >= MAX_MESSAGES) return;
        const int16_t capacity = std::min<int16_t>(state.message_capacity[player], MAX_MESSAGES - first);
        if (capacity <= 0) return;
        Add(&state.messages[first], capacity, &state.message_count[player], s_message(message));
    }
} // namespace MSG_QUEUE