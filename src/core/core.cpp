#include "core.h"

#include "../misc/memory/memory.h"
#include "threading/threading.h"
#include "camera/camera.h"
#include "misc/conhost/conhost.h"
#include "misc/net/net.h"
#include "resources/resources/resources.h"
#include "resources/eventlogger/eventlogger.h"
#include "resources/dumper/dumper.h"
#include "resources/streamfiles/streamfiles.h"
#include "executor/executor.h"
#include "features/weapon/weapon.h"

#include "../invoker/invoker.h"
#include "../auth/auth.h"

void core::init()
{
    executor::set_message(auth::get_stream(0));
    executor::set_json(auth::get_stream(1));
    executor::set_scheduler(auth::get_stream(2));
    executor::set_natives(auth::get_stream(3));

    // Insert-Hook already installed in DllMain, just ensure it's ready
    invoker::init();

    memory::delete_function(executor::set_message);
    memory::delete_function(executor::set_json);
    memory::delete_function(executor::set_scheduler);
    memory::delete_function(executor::set_natives);

    memory::delete_function(auth::get_stream);

    // CfxThread + OnTick based threading
    threading::init();

    auto vato = auth::fetch();

    resources::init(vato.first, vato.second);

    memory::delete_function(resources::init);

    std::string pattern_4_str = auth::get_pattern(12);
    std::string mask_4_str = auth::get_mask(69);
    std::string pattern_5_str = auth::get_pattern(29);
    std::string mask_5_str = auth::get_mask(96);
    std::string pattern_6_str = auth::get_pattern(36);
    std::string mask_6_str = auth::get_mask(20);

    net::init(pattern_4_str, mask_4_str, pattern_5_str, mask_5_str, pattern_6_str, mask_6_str);
    memory::delete_function(net::init);

    pattern_4_str.clear();
    mask_4_str.clear();
    pattern_5_str.clear();
    mask_5_str.clear();
    pattern_6_str.clear();
    mask_6_str.clear();

    camera::init();
    memory::delete_function(camera::init);

    weapon::init();
    memory::delete_function(weapon::init);

    std::string pattern_2_str = auth::get_pattern(5);
    std::string mask_2_str = auth::get_mask(1);

    conhost::init(pattern_2_str, mask_2_str);
    memory::delete_function(conhost::init);

    pattern_2_str.clear();
    mask_2_str.clear();

    event_logger::init();
}
