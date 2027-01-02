// What ValEngine does on Windows and the Mac does not do yet. Each one says so to who asks, and nothing here pretends to have worked.
#include "update/install.h"
#include "update/updater.h"

// New versions: the releases of ValEngine are only for Windows, so nobody asks for them
std::string update::opened(const std::filesystem::path&) { return {}; }
struct update::Updater::State {};
update::Updater::Updater(std::filesystem::path, const std::string&, Source) {}
update::Updater::~Updater() = default;
void update::Updater::check() {}
void update::Updater::start() {}
void update::Updater::cancel() {}
update::Updater::View update::Updater::view() const { return {}; }
