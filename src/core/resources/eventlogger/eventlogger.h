#ifndef EVENT_LOGGER_H
#define EVENT_LOGGER_H

#include <string>
#include <vector>

struct event_t
{
    std::string eventName;
    std::string eventPayload;
    std::string resource;
};

namespace event_logger
{
    void unblock_client_event(std::string event_name);
    void block_client_event(std::string event_name);

    void unblock_server_event(std::string event_name);
    void block_server_event(std::string event_name);

    void set_log_client_events(bool value);
    void set_log_server_events(bool value);

    std::vector<event_t> get_client_events();
    std::vector<event_t> get_server_events();

    void clear_client_events();
    void clear_server_events();

    void yoink_client_event(std::string event);

    void log_client_event(event_t event);
    void log_server_event(event_t event);

    std::vector<std::string> get_client_blocked_events();
    std::vector<std::string> get_server_blocked_events();

    bool is_hooked();
    std::pair<__int64, __int64> get_original();

	bool init();
}

#endif