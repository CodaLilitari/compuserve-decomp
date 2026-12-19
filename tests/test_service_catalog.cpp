#include "../src/client/service_catalog.h"
#include <set>
using namespace classic;

int main() {
    std::set<int> ids;
    for (auto& section : sections) {
        if (!ids.insert(section.id).second || resolve(section.keyword) != section.id ||
            resolve(section.name) != section.id) return 1;
    }
    if (ids.size() != 12 || sections[2].id != Computing || sections[11].id != Shopping) return 2;
    for (auto& item : destinations) {
        if (!ids.insert(item.id).second || resolve(std::string("CIS:") + item.keyword) != item.id)
            return 3;
    }
    if (resolve(" go  cis:mail ") != Inbox || resolve("cis:CbHmi") != Chat ||
        resolve("go apple") != Graphic || resolve("top") != Home ||
        resolve("CIS:") || resolve("  ") || resolve("NOT_A_SERVICE")) return 4;
}
