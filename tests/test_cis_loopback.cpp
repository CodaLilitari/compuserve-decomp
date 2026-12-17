// Live Localhost TCP Loopback Test: CompuServe Gateway + ESC-I + B+ CRC-16-CCITT + Multi-CAP HMI
#include "cis_session.h"
#include "cis_eras.h"
#include <cassert>
#include <cstdio>

int main() {
    cis::CisServer srv;
    assert(srv.start("127.0.0.1", 0));
    uint16_t port = srv.bound_port();
    assert(port > 0);
    std::printf("[OK] CisServer listening on 127.0.0.1:%u\n", port);

    cis::CisClient cli;
    assert(cli.connect_and_login("127.0.0.1", port, "70000,1234", "secret95", cis::kEscIdCsi301Term));
    std::printf("[OK] Gateway logon + ;HMI*PC3 + ESC-I (%s) + ENQ/DLE++DLE0 handshake succeeded\n",
                cli.negotiated_esc_id().c_str());

    // 1. DAP (CAP 0x01) GO page navigation
    cis::DapMenuPage main_pg, forum_pg;
    assert(cli.dap_get_page("CIS:MAIN", main_pg));
    assert(main_pg.keyword == "CIS:MAIN" && main_pg.items.size() >= 5);
    assert(cli.dap_get_page("CIS:FORUMS", forum_pg));
    assert(forum_pg.keyword == "CIS:FORUMS");
    std::printf("[PASS] DAP (CAP 0x01): fetched %s (%zu items) and %s\n",
                main_pg.keyword.c_str(), main_pg.items.size(), forum_pg.keyword.c_str());

    // 2. FAP (CAP 0x03) Forums: list, read body, post new message, re-verify
    std::vector<cis::ForumMessage> fmsgs;
    assert(cli.fap_list_messages(fmsgs));
    assert(fmsgs.size() >= 2);
    std::string body;
    assert(cli.fap_read_body(fmsgs[0].id, body) && !body.empty());
    uint32_t new_fid = 0;
    assert(cli.fap_post_message("WinCIM", "Loopback Test Post", "Verified over B+ CRC-16!", new_fid));
    assert(new_fid > 1000);
    assert(cli.fap_read_body(new_fid, body) && body == "Verified over B+ CRC-16!");
    std::printf("[PASS] FAP (CAP 0x03): listed %zu msgs, posted #%u and read back body\n", fmsgs.size(), new_fid);

    // 3. EMP (CAP 0x02) EasyPlex Mail: list, send, read back
    std::vector<cis::MailMessage> mms;
    assert(cli.emp_list_mail(mms) && !mms.empty());
    uint32_t new_mid = 0;
    assert(cli.emp_send_mail("70000,1001", "Re: Welcome", "EasyPlex EMP test OK.", new_mid));
    std::string mbody;
    assert(cli.emp_read_mail(new_mid, mbody) && mbody == "EasyPlex EMP test OK.");
    std::printf("[PASS] EMP (CAP 0x02): listed inbox, sent #%u and read back\n", new_mid);

    // 4. RTC CB Simulator: set handle, send to Channel 1, listen back
    assert(cli.rtc_set_nickname("Vespera"));
    assert(cli.rtc_send_room(1, "Testing live CompuServe CB Simulator over TCP!"));
    std::vector<cis::CbChatLine> cb;
    assert(cli.rtc_listen(cb) && cb.size() >= 3);
    assert(cb.back().handle == "Vespera");
    std::printf("[PASS] RTC (CB Simulator): handle set, sent & received %zu channel lines\n", cb.size());

    // 5. Core HMI Quotes & Weather + NSP News Wire
    std::vector<cis::StockQuote> qs;
    assert(cli.hmi_get_quotes({"HRB", "DEC"}, qs) && qs.size() == 2);
    std::string wx;
    assert(cli.hmi_get_weather("CMH", wx) && wx.find("Columbus") != std::string::npos);
    std::vector<std::pair<std::string, std::string>> stories;
    assert(cli.nsp_list_stories(stories) && stories.size() >= 2);
    std::printf("[PASS] HMI Quotes (%zu), Weather (%s), NSP News (%zu stories)\n", qs.size(), wx.c_str(), stories.size());

    // 6. B+ File Transfers: download both RLE 256x192 and GIF87a 64x48 and decode live!
    std::vector<uint8_t> rle_raw, gif_raw;
    assert(cli.dap_download_file("BANNER.RLE", rle_raw));
    cis::ImageRGBA rimg, gimg;
    assert(cis::rle_decode(rle_raw.data(), rle_raw.size(), rimg) && rimg.width == 256 && rimg.height == 192);
    assert(cli.dap_download_file("BADGE.GIF", gif_raw));
    assert(cis::gif_decode(gif_raw.data(), gif_raw.size(), gimg) && gimg.width == 64 && gimg.height == 48);
    std::printf("[PASS] B+ File Downloads: RLE (%zu B -> 256x192) & GIF87a (%zu B -> 64x48) decoded cleanly\n",
                rle_raw.size(), gif_raw.size());

    uint32_t tx = cli.packets_sent(), rx = cli.packets_received();
    cli.disconnect();
    srv.stop();
    std::printf("ALL LIVE TCP LOOPBACK TESTS PASSED (TX=%u RX=%u B+ HMI frames).\n", tx, rx);
    return 0;
}
