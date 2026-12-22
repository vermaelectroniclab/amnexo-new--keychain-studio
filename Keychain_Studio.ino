#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include <MD_MAX72xx.h>
#include <SPI.h>
#include <DNSServer.h>   // makes the phone open the page automatically
#include <ESPmDNS.h>     // lets you also use http://keychain.local

// DIN=6, CLK=4, CS=7
MD_MAX72XX mx(MD_MAX72XX::FC16_HW, 6, 4, 7, 1);  // if the display looks flipped, try GENERIC_HW / PAROLA_HW
WebServer server(80);
DNSServer dns;
const IPAddress apIP(10, 0, 0, 1);   // easy address: http://10.0.0.1
bool bootShow = false;               // scrolls the WiFi name + address once at power-on
String bootSaved;
Preferences prefs;

uint8_t  frames[32][8];
uint8_t  nFrames = 0, curFrame = 0;
uint16_t speedMs = 200;
uint8_t  mode = 0;            // 0 = animation, 1 = text, 2 = auto (playlist)
String   text = "HELLO";
uint16_t textSpeed = 80;
uint8_t  bright = 3;

// ---- Auto Play (playlist): up to 16 animations ----
#define PL_MAX 16
uint8_t  pl[PL_MAX][32][8];
uint8_t  plLen[PL_MAX];
uint16_t plMs[PL_MAX];
uint8_t  plCount = 0, plCur = 0, plFrame = 0, plDur = 5, plShuffle = 0;
uint32_t plStart = 0;

// ---- TTP223 touch sensor ----
#define TOUCH_PIN 3            // TTP223 signal (I/O) pin -> change this number if you wired another GPIO
#define TOUCH_ACTIVE HIGH      // TTP223 gives HIGH while touched
#define HOLD_SHOW_MS 1500      // after 1.5 s of holding, a progress bar appears
#define HOLD_RESET_MS 10000    // hold 10 s = factory reset
#define LIB_COUNT 150    // animations inside the library below
uint8_t  libIdx = 0;           // which library animation is playing (for touch taps)
uint32_t saveDue = 0, restartAt = 0;
bool     touchBusy = false;
bool     touchOn = true;       // tap on/off (switch on the web page)
String   wifiPass = "12345678";

uint8_t textCols[600];
int textLen = 0;
int scrollPos = -8;

// =====================================================
//  150 ANIMATIONS (library) - these run inside the phone web page
//  Format: ["Name", speed_ms, "hex of the frames"]
//  To add a new animation, just add one more line to the list
// =====================================================
// =====================================================
//  150 ANIMATIONS (served to the phone as /lib.js)
//  Format: ["Name", speed_ms, "hex of the frames"]
//  To add a new animation, add one more line to the LIB list
// =====================================================
const char LIBJS[] PROGMEM = R"JS(
const LIB=[
["I ♥ U",350,"7e18181818187e007e18181818187e0066ffffff7e3c180066ffffff7e3c18006666666666663c006666666666663c000000000000000000"],
["I ♥ U Beat",200,"7e18181818187e007e18181818187e007e18181818187e0000247e7e3c18000066ffffff7e3c180000247e7e3c18000066ffffff7e3c180000247e7e3c18000066ffffff7e3c18006666666666663c006666666666663c006666666666663c000000000000000000"],
["I ♥ U Pop",110,"000000000000000000001818183c00007e18181818187e007e18181818187e007e18181818187e007e18181818187e00000000181800000000003c3c3c18000066ffffff7e3c180066ffffff7e3c180066ffffff7e3c180066ffffff7e3c1800000000181800000000002424241800006666666666663c006666666666663c006666666666663c006666666666663c000000000000000000"],
["I ♥ U Shake",120,"fc3030303030fc007e18181818187e003f0c0c0c0c0c3f007e18181818187e00ccfefefefc78300066ffffff7e3c1800337f7f7f3f1e0c0066ffffff7e3c1800cccccccccccc78006666666666663c003333333333331e006666666666663c00"],
["I ♥ U Bounce",160,"7e18181818187e0018181818187e00007e18181818187e00007e18181818187e66ffffff7e3c1800ffffff7e3c18000066ffffff7e3c18000066ffffff7e3c186666666666663c0066666666663c00006666666666663c00006666666666663c"],
["Heart Then I U",200,"000000181800000000003c3c3c18000066ffffff7e3c180066ffffff7e3c180066ffffff7e3c18007e18181818187e007e18181818187e007e18181818187e006666666666663c006666666666663c006666666666663c0066ffffff7e3c180066ffffff7e3c1800"],
["I ♥ U Heart Fill",150,"6699818142241800669981814224180066998181423c1800669981817e3c1800669981ff7e3c18006699ffff7e3c180066ffffff7e3c180066ffffff7e3c180066ffffff7e3c180066ffffff7e3c18007e18181818187e007e18181818187e007e18181818187e006666666666663c006666666666663c006666666666663c000000000000000000"],
["I LOVE U Letters",220,"7e18181818187e007e18181818187e0000000000000000006060606060607e006060606060607e003c66666666663c003c66666666663c0066666666663c180066666666663c18007e60607860607e007e60607860607e0000000000000000006666666666663c006666666666663c0066ffffff7e3c180066ffffff7e3c18000000000000000000"],
["I LOVE YOU Letters",220,"7e18181818187e007e18181818187e0066ffffff7e3c180066ffffff7e3c180066663c181818180066663c18181818003c66666666663c003c66666666663c006666666666663c006666666666663c0066ffffff7e3c180066ffffff7e3c18000000000000000000"],
["LOVE U Letters",220,"6060606060607e006060606060607e003c66666666663c003c66666666663c0066666666663c180066666666663c18007e60607860607e007e60607860607e0000000000000000006666666666663c006666666666663c0066ffffff7e3c180066ffffff7e3c18000000000000000000"],
["LOVE Pop",110,"000010101000000000202020202000006060606060607e006060606060607e006060606060607e000000181818000000003c2424242400003c66666666663c003c66666666663c003c66666666663c00000018181800000000242424243c000066666666663c180066666666663c180066666666663c18000000181010000000003c2038202000007e60607860607e007e60607860607e007e60607860607e000000183c1800000000247e7e3c3c000066ffffff7e3c180066ffffff7e3c180066ffffff7e3c1800"],
["I LOVE U Flash",150,"7e18181818187e0081e7e7e7e7e781ff6060606060607e009f9f9f9f9f9f81ff3c66666666663c00c39999999999c3ff66666666663c18009999999999c3e7ff7e60607860607e00819f9f879f9f81ff6666666666663c00999999999999c3ff66ffffff7e3c18009900000081c3e7ff66ffffff7e3c1800"],
["I LOVE U Scroll",90,"000000000000000007010101010107003f0c0c0c0c0c3f00f86060606060f800c30303030303c3001818181818181f00c0c1c1c1c1c1fc00070c0c0c0c0ce7003c66666666663c00e63636363633e10033b3b3b3b39e0c009b9b9b9b9bf36300dfd8d8ded8981f00fcc0c0f0c0c0fc00e10101810101e0000c0c0c0c0c0c07006666666666663c00303030303030e0008387878783810000193f3f3f1f0f0600ccfefefefc78300060f0f0f0e0c080000080808000000000"],
["Heartbeat Calm",300,"00247e7e3c18000000247e7e3c18000066ffffff7e3c180000247e7e3c180000"],
["Heart Dark Gap",90,"069981814224180046898181422418006681818142241800629181814224180060998181422418006498818142241800669880814224180066998080422418006699818040241800669981814020180066998181422010006699818142240000669981814204080066998181020418006699810102241800669901014224180066190181422418002619818142241800"],
["Heart Fill Center",160,"669981ff422418006699ffff7e24180066ffffff7e3c180066ffffff7e3c180066ffffff7e3c180066ffffff7e3c180066ffffff7e3c180066ffffff7e3c180066ffffff7e3c180066ffffff7e3c1800"],
["Heart Zoom",110,"00000018180000000000143c1c08000000247e7e3c18000066ffffff7e3c180066ffffff7e3c180000247e7e3c1800000000143c1c080000"],
["Heart Bounce",160,"66ffffff7e3c1800ffffff7e3c18000066ffffff7e3c18000066ffffff7e3c18"],
["Heart Shake",110,"ccfefefefc78300066ffffff7e3c1800337f7f7f3f1e0c0066ffffff7e3c1800"],
["Heart Glow",450,"669981814224180066ffffff7e3c1800"],
["Heart Flash",300,"66ffffff7e3c18009900000081c3e7ff"],
["ECG Heartbeat",110,"000c0c1cf706060000181838ef0c0c0000303070df181800006060e03f30300000c040407f606000000000007f40c00000000001ff00000000010103fe00000000030307fd0101000006060efb030300"],
["Face Blink smile",250,"3c42a581a599423c3c42a581a599423c3c42a581a599423c3c42a581a599423c3c428181a599423c"],
["Face Blink sad",250,"3c42a58199a5423c3c42a58199a5423c3c42a58199a5423c3c42a58199a5423c3c42818199a5423c"],
["Face Blink laugh",250,"3c42a581bd99423c3c42a581bd99423c3c42a581bd99423c3c42a581bd99423c3c428181bd99423c"],
["Smile to sad",420,"3c42a581a599423c3c42a581a599423c3c42a58199a5423c3c42a58199a5423c"],
["Smile to o",420,"3c42a581a599423c3c42a581a599423c3c42a5819999423c3c42a5819999423c"],
["Smile to flat",420,"3c42a581a599423c3c42a581a599423c3c42a58181bd423c3c42a58181bd423c"],
["Smile to laugh",420,"3c42a581a599423c3c42a581a599423c3c42a581bd99423c3c42a581bd99423c"],
["Look Around",350,"3c42c981a599423c3c42a581a599423c3c429381a599423c3c42a581a599423c"],
["Nod Yes",250,"3c42a581a599423c003c42a581a599423c42a581a599423c003c42a581a59942"],
["Cat Blink",250,"81c3ffdbffe77e3c81c3ffdbffe77e3c81c3ffdbffe77e3c81c3ffdbffe77e3c81c3ffffffe77e3c"],
["Cat Wink",350,"81c3ffdbffe77e3c81c3ffdbffe77e3c81c3ffdbffe77e3c81c3ffdfffe77e3c"],
["Cat Ear Flick",300,"81c3ffdbffe77e3c81c3ffdbffe77e3c81c3ffdbffe77e3c80c3ffdbffe77e3c"],
["Cat Bounce",200,"81c3ffdbffe77e3cc3ffdbffe77e3c0081c3ffdbffe77e3c0081c3ffdbffe77e"],
["Cat Shake",150,"0286feb6fecefc7881c3ffdbffe77e3c40617f6d7f733f1e81c3ffdbffe77e3c"],
["Bunny Ears",300,"4242427edbffe77e8142427edbffe77e"],
["Bunny Blink",250,"4242427edbffe77e4242427edbffe77e4242427edbffe77e4242427edbffe77e4242427effffe77e"],
["Bunny Hop",200,"4242427edbffe77e42427edbffe77e004242427edbffe77e004242427edbffe7"],
["Ghost Wobble",250,"3c7edbffffffffdb3c7edbffffffffb6"],
["Ghost Blink",250,"3c7edbffffffffdb3c7edbffffffffdb3c7edbffffffffdb3c7edbffffffffdb3c7effffffffffdb"],
["Ghost Float",260,"3c7edbffffffffdb7edbffffffffdb003c7edbffffffffb6003c7edbffffffff"],
["Skull Chomp",300,"7effdbdbff3c2a007effdbdbff3c002a"],
["Skull Blink",300,"7effdbdbff3c2a007effdbdbff3c2a007effdbdbff3c2a007effffffff3c2a00"],
["Skull Bounce",220,"7effdbdbff3c2a00ffdbdbff3c2a00007effdbdbff3c2a00007effdbdbff3c2a"],
["Invader Classic",400,"183c7edbff245aa5183c7edbff5a8142"],
["Invader March",300,"3078fcb6fe48b44a183c7edbff5a81420c1e3f6d7f122d52183c7edbff5a8142"],
["Crab Invader",350,"99bdffdbff5a428199bdffdbff245a24"],
["Crab March",300,"327afeb6feb4840299bdffdbff245a244c5e7f6d7f2d214099bdffdbff245a24"],
["Squid March",300,"3078fcb6feb40284183c7edbff245aa50c1e3f6d7f2d4021183c7edbff245aa5"],
["Pacman Chomp",180,"3c6ef8f0f0f87e3c3c6effffffff7e3c"],
["Rain Light",90,"aa0000550000aa000000550000aa000000550000aa000055550000aa000055000000aa000055000000aa0000550000aa"],
["Rain Heavy",80,"924924924924924949249249249249242492492492492492"],
["Rain Slant Right",90,"84081021428408104284081021428408214284081021428410214284081021420810214284081021"],
["Rain Slant Left",90,"84422110088442210884422110088442100884422110088421100884422110084221100884422110"],
["Storm",110,"84104208218410421042082184104208420821841042082108218410420821842184104208218410ffffffffffffffff841042082184104210420821841042084208218410420821082184104208218421841042082184100000000000000000ffffffffffffffff"],
["Snow",260,"80002000080002000020000800020080200008000200800000080002008000200800020080002000000200800020000802008000200008000080002000080002"],
["Blizzard",90,"92004900240092000049002400920049490024009200490000240092004900242400920049002400009200490024009292004900240092000049002400920049"],
["Sun Pulse",200,"00183cbdbd3c180081423c3c3c3c428100183cbdbd3c18000000183c3c180000"],
["Night Moon",450,"3c71e0e0e2e0713c3e70e2e0e0e1703c"],
["Lightning",120,"0c18307e183060c000000000000000000c18307e183060c00000000000000000000000000000000000000000000000000000000000000000"],
["Lightning Flash",150,"0c18307e183060c0f3e7cf81e7cf9f3f0c18307e183060c0000000000000000000000000000000000000000000000000"],
["Wave",90,"0002070588d8702000040e0b11b0e04000081c162261c1800010382c44c2830100207058888507020040e0b0110b0e040080c16122161c08000183c2442c3810"],
["Wave Reverse",90,"0040e0a0111b0e04002070d0880d0702001038684486830100081c342243c18000040e1a11a1e0400002070d88d0702000018386446838100080c14322341c08"],
["Fire",150,"08183a3efefe7c381018b8bcfefe7c380898bafcfefe7c38"],
["Bell Ring",120,"183c3c7e7eff0018307878fcfcfe0030183c3c7e7eff00180c1e1e3f3f7f000c"],
["Battery Charge",250,"0000fe8383fe00000000fec3c3fe00000000fee3e3fe00000000fef3f3fe00000000fefbfbfe00000000fefffffe00000000fefffffe0000"],
["Hourglass",300,"ff7e3c18182442ffff423c1818247effff422418183c7effff422418183c7eff"],
["Dice Roll",300,"7e81a1999985817e7e8181999981817e7e81a59999a5817e7e81a1818185817e7e81a58181a5817e7e8181999981817e7e81a59999a5817e"],
["Radar",110,"08080818180000000102041818000000000000181f00000000000018180402010000001818080808000000181820408000000018f80000008040201818000000"],
["Radar Double",120,"0808081818080808010204181820408000000018ff0000008040201818040201101010181808080801020418182040800000001ff80000008040201818040201"],
["Radar Cross",140,"08080818ff080808814224181824428110101018ff0808088142241818244281"],
["Ring Chase",40,"8000000000000000400000000000000020000000000000001000000000000000080000000000000004000000000000000200000000000000010000000000000000010000000000000000010000000000000000010000000000000000010000000000000000010000000000000000010000000000000000010000000000000002000000000000000400000000000000080000000000000010000000000000002000000000000000400000000000000080000000000000800000000000008000000000000080000000000000800000000000008000000000000080000000000000"],
["Ring Comet",40,"8080808000000000c080800000000000e080000000000000f00000000000000078000000000000003c000000000000001e000000000000000f00000000000000070100000000000003010100000000000101010100000000000101010100000000000101010100000000000101010100000000000101010100000000000101030000000000000107000000000000000f000000000000001e000000000000003c000000000000007800000000000000f000000000000080e000000000008080c00000000080808080000000808080800000008080808000000080808080000000"],
["Ring Comet Long",40,"80808080808080c0c080808080808080e080808080808000f080808080800000f880808080000000fc80808000000000fe80800000000000ff80000000000000ff010000000000007f010100000000003f010101000000001f010101010000000f010101010100000701010101010100030101010101010101010101010101030001010101010107000001010101010f000000010101011f000000000101013f000000000001017f00000000000001ff00000000000080ff00000000008080fe00000000808080fc00000080808080f800008080808080f000808080808080e0"],
["Ring Comet Reverse",40,"8080808000000000008080808000000000008080808000000000008080808000000000008080808000000000008080c000000000000080e000000000000000f00000000000000078000000000000003c000000000000001e000000000000000f0000000000000107000000000001010300000000010101010000000101010100000001010101000000010101010000000101010100000000030101000000000007010000000000000f000000000000001e000000000000003c000000000000007800000000000000f000000000000000e080000000000000c080800000000000"],
["Inner Ring Comet",50,"0040404040000000006040400000000000704000000000000078000000000000003c000000000000001e000000000000000e020000000000000602020000000000020202020000000000020202020000000000020202020000000000020206000000000000020e000000000000001e000000000000003c0000000000000078000000000000407000000000004040600000000040404040000000404040400000"],
["Core Ring Spin",70,"00002020200000000000302000000000000038000000000000001c000000000000000c04000000000000040404000000000000040404000000000000040c000000000000001c0000000000000038000000000000203000000000002020200000"],
["Double Ring Chase",60,"8080a0a020000000c080802020200000e080000020300000f00000000038000078000000001c00003c000000040c00001e000004040400000f0004040400000007010c040000000003011d000000000001013901000000000001312101000000000021212101000000000021212101000000000021310101000000000039010300000000001c010700000000040c000f000000040404001e000004040400003c00000c040000007800001c00000000f000003800000080e000003020008080c000002020a0808080000000a0a0a0800000008080a0b000000080808080380000"],
["Two Comets",40,"8080808001010101c080800000010103e080000000000107f00000000000000f780000000000001e3c0000000000003c1e000000000000780f000000000000f007010000000080e003010100008080c001010101808080800001018181808000000081818181000000808081810101008080808001010101c080800000010103e080000000000107f00000000000000f780000000000001e3c0000000000003c1e000000000000780f000000000000f007010000000080e003010100008080c00101010180808080000101818180800000008181818100000080808181010100"],
["Ripple Out",140,"00000018180000000000182424180000003c664242663c003c66c38181c3663cc3810000000081c30000000000000000"],
["Double Ripple",140,"00000018180000000000182424180000003c665a5a663c003c66dbbdbddb663cc3992442422499c3bd66c38181c366bd"],
["Pulse",110,"00000018180000000000183c3c18000000003c3c3c3c0000003c7e7e7e7e3c003c7effffffff7e3c003c7e7e7e7e3c0000003c3c3c3c00000000183c3c180000"],
["Diamond Ripple",110,"0000001818000000000018242418000000182442422418001824428181422418244281000081422442810000000081428100000000000081"],
["Square Ripple",140,"00000018180000000000000000000000007e7e66667e7e000000000000000000ff818181818181ff"],
["Square Pulse",110,"000000181800000000003c3c3c3c0000007e7e7e7e7e7e00ffffffffffffffff007e7e7e7e7e7e0000003c3c3c3c0000"],
["Square Tunnel",160,"ffffffffffffffff0000000000000000"],
["Cross Scan",90,"ff8080808080808040ff4040404040402020ff2020202020101010ff1010101008080808ff0808080404040404ff0404020202020202ff0201010101010101ff020202020202ff020404040404ff040408080808ff080808101010ff101010102020ff202020202040ff404040404040"],
["Diagonal Scan",90,"80010204081020404080010204081020204080010204081010204080010204080810204080010204040810204080010202040810204080010102040810204080"],
["Diagonal Scan Wide",80,"e0c183070e1c3870c183070e1c3870e083070e1c3870e0c1070e1c3870e0c1830e1c3870e0c183071c3870e0c183070e3870e0c183070e1c70e0c183070e1c38"],
["Spiral",80,"f800000000000000ff01010000000000ff01010101010101ff0101010101013fff010101818181ffffe18181818181ffffff8381818181ffffff8383838387ffffff838383c3fffffffff3c3c3c3ffffffffffc7c7c7ffffffffffe7e7ffffffffffffffffffffffffffffe7e7ffffffffffffc7c7c7fffffffff3c3c3c3ffffffff838383c3ffffffff8383838387ffffff8381818181ffffe18181818181ffff010101818181ffff0101010101013fff01010101010101ff01010000000000f800000000000000"],
["Equalizer 8",120,"08181858d8dcffff004044666e6f6fff0000004c6e6fefff00042ceceeefffff4040406bebebfbff046c6c7cfdffffff050505c7c7c7d7ff020a8a8bafefffff"],
["Equalizer 8 Slow",250,"101050d0d8dadbff4050d0d0f5f5fdff019191d1d1fbffff000000000ccfcfff000242c3f7ffffff00206165657d7fff"],
["Stripes Diagonal",100,"cc993366cc993366993366cc993366cc3366cc993366cc9966cc993366cc9933"],
["Stripes Diagonal Back",100,"99cc663399cc6633cc663399cc663399663399cc663399cc3399cc663399cc66"],
["Border Blink",250,"ff818181818181ff00003c3c3c3c0000"],
["Matrix Rain 1",80,"04044440410101000004044440410101010004044440410101010004044440414101010004044440404101010004044444404101010004040444404101010004"],
["Matrix Rain 3",110,"3031230b8a888010103031230b8a888080103031230b8a888880103031230b8a8a8880103031230b0b8a888010303123230b8a888010303131230b8a88801030"],
["Plus X",350,"181818ffff1818188142241818244281"],
["Plus Pulse",110,"00000018180000000000183c3c1800000018187e7e181800181818ffff1818180018187e7e1818000000183c3c180000"],
["X Pulse",110,"000000181800000000002418182400000042241818244200814224181824428100422418182442000000241818240000"],
["Arrow Up",110,"183c7e18181818003c7e1818181800187e1818181800183c1818181800183c7e18181800183c7e18181800183c7e18181800183c7e18181800183c7e18181818"],
["Arrow Down",110,"00181818187e3c181800181818187e3c3c1800181818187e7e3c180018181818187e3c180018181818187e3c180018181818187e3c180018181818187e3c1800"],
["Arrow Right",110,"0004067f7f060400000203bfbf030200000181dfdf8101000080c0efefc08000004060f7f7604000002030fbfb302000001018fdfd18100000080cfefe0c0800"],
["Arrow Left",110,"002060fefe6020000040c0fdfdc04000008081fbfb818000000103f7f7030100000206efef06020000040cdfdf0c0400000818bfbf1808000010307f7f301000"],
["Chevrons Right",120,"4422118888112244221188444488112211884422224488118844221111224488"],
["Chevrons Left",120,"2244881111884422448811222211884488112244442211881122448888442211"],
["Chevrons Up",120,"2442811824428118428118244281182481182442811824421824428118244281"],
["Chevrons Down",120,"1881422418814224241881422418814242241881422418818142241881422418"],
["Ghost Boo",300,"3c7edbffffffffdb3c7edbffffffffdb3c7edbffe7e7ffdb3c7edbffe7e7ffdb"],
["Ghost Scared",90,"3c7edbffe7e7ffdb78fcb6fececefeb63c7edbffe7e7ffdb1e3f6d7f73737f6d"],
["Ghost Laugh",200,"3c7edbffbdc3ffdb3c7edbffbdc3ffb67edbffbdc3ffdb003c7edbffbdc3ffb6"],
["Cat Wink Left",350,"81c3ffdbffe77e3c81c3ffdbffe77e3c81c3ffdbffe77e3c81c3fffbffe77e3c"],
["Cat Meow",300,"81c3ffdbffe77e3c81c3ffdbffe77e3c81c3ffdbffe7663c81c3ffdbffe7663c"],
["Cat Meow Ears",250,"81c3ffdbffe77e3c80c3ffdbffe77e3c01c3ffdbffe7663c81c3ffdbffe7663c"],
["Cat Ear Flick Left",280,"81c3ffdbffe77e3c81c3ffdbffe77e3c81c3ffdbffe77e3c01c3ffdbffe77e3c"],
["Cat Surprised",420,"81c3ffdbffe77e3c81c3ffdbffe77e3c81c3ffdbdbe77e3c81c3ffdbdbe77e3c"],
["Cat Look Around",330,"81c3ffb7ffe77e3c81c3ffdbffe77e3c81c3ffedffe77e3c81c3ffdbffe77e3c"],
["Cat Pop",120,"00000018180000000000243c3c3c000081c3ffdbffe77e3c81c3ffdbffe77e3c81c3ffdbffe77e3c0000243c3c3c0000"],
["Heart Face Blink",260,"66ffdbff7e3c180066ffdbff7e3c180066ffdbff7e3c180066ffdbff7e3c180066ffffff7e3c1800"],
["Heart Face Wink",320,"66ffdbff7e3c180066ffdbff7e3c180066ffdbff7e3c180066ffdfff7e3c1800"],
["Cat and Heart",450,"81c3ffdbffe77e3c81c3ffdbffe77e3c66ffffff7e3c180066ffffff7e3c1800"],
["Bunny and Heart",450,"4242427edbffe77e4242427edbffe77e66ffffff7e3c180066ffffff7e3c1800"],
["Cat and Ghost",450,"81c3ffdbffe77e3c81c3ffdbffe77e3c3c7edbffffffffdb3c7edbffffffffdb"],
["Cat and Smiley",450,"81c3ffdbffe77e3c81c3ffdbffe77e3c3c42a581a599423c3c42a581a599423c"],
["Ghost and Skull",450,"3c7edbffffffffdb3c7edbffffffffdb7effdbdbff3c2a007effdbdbff3c2a00"],
["Cat and Bunny",450,"81c3ffdbffe77e3c81c3ffdbffe77e3c4242427edbffe77e4242427edbffe77e"],
["Bunny Pop",110,"0000000818000000000004042c3400000000003c5a7e3c004242427edbffe77e4242427edbffe77e4242427edbffe77e0000003c5a7e3c00"],
["Ghost Pop",110,"00000008180000000000182c3c3c0000003c5a7e7e7e5a003c7edbffffffffdb3c7edbffffffffdb3c7edbffffffffdb003c5a7e7e7e5a00"],
["Cat Nod",250,"81c3ffdbffe77e3c0081c3ffdbffe77e81c3ffdbffe77e3c0081c3ffdbffe77e"],
["Bouncing Ball",70,"c0c00000000000000000606000000000000000003030000000000000000018180000000c0c0000000000060600000000000003030000000000000006060000000000000000000c0c000000001818000000003030000000006060000000000000000000c0c00000000000000060600000000000003030000000000018180000000c0c0000000000000000060600000000000000000303000000000000000006060000000c0c000000000018180000000000003030000000000000006060000000"],
["Snake Crawl",60,"8080808080000000c080808000000000e080800000000000f080000000000000f8000000000000007c000000000000003e000000000000001f000000000000000f0100000000000007010100000000000301010100000000010101010100000000010101010100000000010101010100000000010101010100000000010101030000000000010107000000000000010f000000000000001f000000000000003e000000000000007c00000000000000f800000000000080f000000000008080e000000000808080c0000000808080808000008080808080000080808080800000"],
["Clock Hand",90,"1010101818000000040808181800000001020c18180000000000071818000000000000181f000000000000181c02010000000018180804020000001818080808000000181820202000000018382040800000001878800000000000f81800000000806018180000004020201818000000"],
["Propeller",90,"000000ffff000000c06030180c060301181818181818181803060c183060c080"],
["Sine Wave",100,"0205000088007000040a00011000e000081400022000c1001028000440008300205000088000070040a0001001000e008041002002001c000182004004003800"],
["Checkerboard",250,"aa55aa55aa55aa5555aa55aa55aa55aacccc3333cccc33333333cccc3333cccc"],
["Knight Rider",70,"000000e0e0000000000000707000000000000038380000000000001c1c0000000000000e0e000000000000070700000000000007070000000000000e0e0000000000001c1c00000000000038380000000000007070000000"],
["Loading Bar",200,"0000ff8181ff00000000ffc1c1ff00000000ffe1e1ff00000000fff1f1ff00000000fff9f9ff00000000fffdfdff00000000ffffffff00000000ffffffff0000"],
["Wifi Signal",250,"000000000000001800000000003c42180000007e813c42180000000000000000"],
["Butterfly",200,"24e7ffff7ee7c34224667e7e3c664200241818181818180024667e7e3c664200"],
["Bird Flap",160,"8142422424181800000000669900000000001818242442810000006699000000"],
["Flower Bloom",250,"00000000000018180000000018181818000000183c18181800183c181818181818245a5a24181818187eff7e1818181818245a5a241818180000000000000000"],
["Twinkle",150,"004200c000a0c0003250000002a0800000d0400020e080000040002100a884010042004041a180000044050000a4800000c0000001a080010040400002a080840040110800a082400040022002a28800"],
["Eye Look",220,"003c429999423c00003c42e1e1423c00003c42e1e1423c00003c429999423c00003c428787423c00003c428787423c00003c429999423c00000000ff00000000003c429999423c00"],
["Rocket Launch",70,"00000000000000000000000000000018000000000000183c0000000000183c3c00000000183c3c3c000000183c3c3c7e0000183c3c3c7e5a00183c3c3c7e5a24183c3c3c7e5a18003c3c3c7e5a2400003c3c7e5a180000003c7e5a24000000007e5a1800000000005a2400000000000018000000000000000000000000000000"],
["Heart Break",200,"00667e7e3c18000000667e7e3c1800000066766e3408000000c3e3c7620400000000c3e3c7620400000000c3e3c762040000000000c3e3c70000000000000000"],
["Falling Blocks",80,"c0c000000000000000c0c000000000000000c0c000000000000000c0c000000000000000c0c000000000000000c0c000000000000000c0c00c0c00000000c0c0000c0c000000c0c000000c0c0000c0c00000000c0c00c0c0000000000c0cc0c000000000000cccc0000000000000cccc303000000000cccc003030000000cccc000030300000cccc000000303000cccc000000003030cccc000000000030fccc000000000000fcfc030300000000fcfc000303000000fcfc000003030000fcfc000000030300fcfc000000000303fcfc000000000003fffc000000000000ffff000000000000ffff0000000000000000000000000000ffff0000000000000000"],
["Raindrop Splash",90,"10100000000000000010100000000000000010100000000000000010100000000000000010100000000000000010000000000000000000180000000000002418000000000042003c000000000000006600000000000000810000000000000000"],
["Zigzag",90,"01020408102040800205081020408000040a11204080000008142241800000001028448201000000205088040201000040a0100804020100804020100804020100804020100805020000804020110a04000000804122140800000001824428100000010204885020000102040810a040"],
["Cloud Drift",120,"0000000000000000000000000101000000000001030300000000000307070000000001070f0f00000000030f1f1f00000000061f3f3f000000000c3e7f7f00000000187cfefe0000000030f8fcfc0000000060f0f8f800000000c0e0f0f00000000080c0e0e0000000000080c0c00000000000008080000000000000000000000000000000000000"]
];
)JS";

const char PAGE[] PROGMEM = R"HTML(
<!DOCTYPE html><html><head><meta charset=utf-8><meta name=viewport content="width=device-width,initial-scale=1,viewport-fit=cover"><meta name=theme-color content="#ffc400"><meta name=apple-mobile-web-app-capable content=yes><title>Amnexo Keychain</title>
<style>
:root{--led:#ff2b2b;--loff:#3d1212;--scr:#140808;--bg:#fff6dc;--dot:#ffe29a;--card:#fff;--bd:#ffd84a;--sh:#ffe08a;--tx:#3a2a1a;--mut:#9a8466;--ac:#ffc400;--act:#3a2a1a;--acs:#d99f00;--sec:#ffe0ef;--sect:#b02a6b;--secs:#ffb5d6;--chip:#fff0c2;--chipt:#7a5a10;--cell:#f3e7c4;--inp:#fff}
html[data-t=sakura]{--bg:#ffeef4;--dot:#ffd0e1;--card:#fff;--bd:#ffb3cf;--sh:#ffd0e1;--tx:#5a2a3c;--mut:#a77890;--ac:#ec4899;--act:#fff;--acs:#be2a78;--sec:#ffe3ee;--sect:#c2377a;--secs:#ffc2d9;--chip:#ffe3ee;--chipt:#a02f68;--cell:#ffe8f0;--inp:#fff}
html[data-t=lavender]{--bg:#f3edff;--dot:#e0d3ff;--card:#fff;--bd:#c9b5ff;--sh:#e0d3ff;--tx:#2f2350;--mut:#7d6fa3;--ac:#8b5cf6;--act:#fff;--acs:#6a3fd6;--sec:#ece4ff;--sect:#5b3fc2;--secs:#cfc0ff;--chip:#ece4ff;--chipt:#5b3fc2;--cell:#ece6fb;--inp:#fff}
html[data-t=peach]{--bg:#fff0e6;--dot:#ffd9bf;--card:#fff;--bd:#ffbd96;--sh:#ffd9bf;--tx:#4a2a1c;--mut:#a07a66;--ac:#ef5b3a;--act:#fff;--acs:#c0401f;--sec:#ffe5d6;--sect:#b5482a;--secs:#ffc7a8;--chip:#ffe5d6;--chipt:#a6431f;--cell:#ffe9db;--inp:#fff}
html[data-t=unicorn]{--bg:#e9fbf4;--dot:#c9f0e0;--card:#fff;--bd:#f0abfc;--sh:#f5d0fe;--tx:#3b1a4a;--mut:#8a6a99;--ac:#d946ef;--act:#fff;--acs:#a21caf;--sec:#dcf7ec;--sect:#0f766e;--secs:#a7e6cf;--chip:#fae8ff;--chipt:#86198f;--cell:#f3e8ff;--inp:#fff}
html[data-t=ocean]{--bg:#e6f4ff;--dot:#c4e3fb;--card:#fff;--bd:#7cc4f5;--sh:#bfe0f8;--tx:#0f2a44;--mut:#5f7f9b;--ac:#0284c7;--act:#fff;--acs:#01639a;--sec:#dff1ff;--sect:#075985;--secs:#a9d6f5;--chip:#dff1ff;--chipt:#075985;--cell:#d6eaf8;--inp:#fff}
html[data-t=forest]{--bg:#0f1f17;--dot:#17301f;--card:#17291f;--bd:#2f6b45;--sh:#0a150f;--tx:#e6f7ec;--mut:#8fb59d;--ac:#34d399;--act:#052e1b;--acs:#1b9b6c;--sec:#1f3a2b;--sect:#a7f3d0;--secs:#10261a;--chip:#1f3a2b;--chipt:#a7f3d0;--cell:#223a2c;--inp:#0f1f17}
html[data-t=neon]{--bg:#0a0a14;--dot:#1a1a33;--card:#12122a;--bd:#8b5cf6;--sh:#3b2a7a;--tx:#f1f0ff;--mut:#9a98c9;--ac:#22ff9c;--act:#06130d;--acs:#12a868;--sec:#231f4d;--sect:#c4b5fd;--secs:#120f2b;--chip:#231f4d;--chipt:#c4b5fd;--cell:#1d1b3d;--inp:#0a0a14}
html[data-t=midnight]{--bg:#0b1220;--dot:#14203a;--card:#111a2e;--bd:#3b5b9a;--sh:#070c17;--tx:#e8eefc;--mut:#8fa3c7;--ac:#60a5fa;--act:#0b1220;--acs:#2f6fc4;--sec:#1b2a4a;--sect:#bfd5ff;--secs:#0d1730;--chip:#1b2a4a;--chipt:#bfd5ff;--cell:#1c2b4a;--inp:#0b1220}
html[data-t=lava]{--bg:#1a0d0a;--dot:#2a1510;--card:#24130e;--bd:#c2410c;--sh:#0f0705;--tx:#fff1ea;--mut:#c79a89;--ac:#ff6a1a;--act:#1a0d0a;--acs:#c2410c;--sec:#3a1e15;--sect:#ffb48a;--secs:#1a0d09;--chip:#3a1e15;--chipt:#ffb48a;--cell:#3a2018;--inp:#1a0d0a}
html[data-t=neon] h3{text-shadow:0 0 10px #22ff9c88}
html[data-t=neon] .box{box-shadow:0 0 16px #8b5cf655}
html[data-t=lava] h3{text-shadow:0 0 10px #ff6a1a77}
html[data-t=midnight] h3{text-shadow:0 0 10px #60a5fa66}
body{-webkit-tap-highlight-color:transparent;touch-action:manipulation;-webkit-text-size-adjust:100%;font-family:ui-rounded,"SF Pro Rounded","Nunito","Quicksand","Segoe UI",system-ui,sans-serif;text-align:center;color:var(--tx);margin:0;padding:12px 12px 90px;background-color:var(--bg);background-image:radial-gradient(var(--dot) 1.5px,transparent 1.6px);background-size:18px 18px}
.hd{background:#fff;border-radius:22px;max-width:340px;margin:2px auto 14px;padding:10px 14px 10px;border:3px solid var(--ac);box-shadow:0 4px 0 var(--sh);color:#111}
.wm{font-family:"Arial Rounded MT Bold","Nunito","Segoe UI",system-ui,sans-serif;font-weight:900;font-style:italic;font-size:40px;font-size:clamp(34px,12vw,50px);line-height:1.05;letter-spacing:-1px;color:#111;white-space:nowrap;animation:bob 3s ease-in-out infinite}
.wm .y{color:#ffc400}
.wm .in{display:inline-block;background:#ffd60a;color:#111;border-radius:.28em;padding:.04em .2em .1em;font-size:.62em;letter-spacing:0;margin-left:.1em;vertical-align:-.06em}
.swoosh{display:block;width:90%;height:11px;margin:1px auto 5px}
.tg{display:flex;align-items:center;justify-content:center;gap:6px;font-weight:800;font-style:italic;font-size:12px;font-size:clamp(10px,3.2vw,13px);letter-spacing:1.2px;color:#111;white-space:nowrap}
.tg b{color:#ffc400;font-size:.7em}
.tg i{flex:1;height:3px;background:#ffc400;border-radius:3px;min-width:8px}
.pill{display:inline-block;background:var(--sec);color:var(--sect);font-weight:800;font-size:11px;letter-spacing:.6px;border-radius:999px;padding:3px 11px;margin-top:4px}
@keyframes bob{0%,100%{transform:translateY(0)}50%{transform:translateY(-3px)}}
@media (prefers-reduced-motion:reduce){.wm{animation:none}}
h3{color:var(--tx);margin:4px 0 8px;font-size:19px;font-weight:800;letter-spacing:.3px}
#g{display:grid;grid-template-columns:repeat(8,1fr);gap:4px;width:100%;max-width:340px;margin:12px auto}
.c{position:relative;background:var(--cell);border-radius:8px}.c:before{content:"";display:block;padding-top:100%}.on{background:var(--led)}
button{-webkit-appearance:none;appearance:none;cursor:pointer;padding:10px 16px;margin:4px;font-size:15px;font-weight:700;border-radius:999px;border:0;background:var(--sec);color:var(--sect);box-shadow:0 3px 0 var(--secs);font-family:inherit}
button:active{transform:translateY(2px);box-shadow:0 1px 0 var(--secs)}
.b{background:var(--ac);color:var(--act);box-shadow:0 3px 0 var(--acs)}
.b:active{box-shadow:0 1px 0 var(--acs)}
.rd{background:#ff5470;color:#fff;box-shadow:0 3px 0 #c92c4c}
input[type=text],input[type=password]{padding:11px 14px;font-size:16px;width:70%;border-radius:999px;border:2px solid var(--bd);background:var(--inp);color:var(--tx);font-family:inherit;outline:none}
input[type=text]:focus,input[type=password]:focus{border-color:var(--ac)}
input[type=range]{accent-color:var(--ac)}
.box{background:var(--card);border:3px solid var(--bd);border-radius:24px;padding:12px;margin:14px auto;max-width:460px;box-shadow:0 5px 0 var(--sh)}
#themes{display:grid;grid-template-columns:repeat(5,1fr);gap:6px;margin-top:6px}
.sw{padding:6px 2px;margin:0;border-radius:14px;background:transparent;box-shadow:none;color:var(--tx);font-size:11px;font-weight:700;line-height:1.2}
.sw i{display:flex;align-items:center;justify-content:center;font-size:17px;font-style:normal;width:36px;height:36px;border-radius:50%;margin:0 auto 3px;border:3px solid var(--card);box-shadow:0 0 0 2px var(--bd)}
.sw small{display:block;font-size:9px;font-weight:600;color:var(--mut)}
.sw.on{background:var(--chip);outline:2px solid var(--ac)}
#lib{display:grid;grid-template-columns:repeat(3,1fr);gap:8px;margin-top:10px}
.card{-webkit-user-select:none;user-select:none;background:var(--chip);border:2px solid var(--bd);border-radius:16px;padding:6px;position:relative;transition:transform .15s}
.card:active{transform:scale(.96)}
.card canvas{width:100%;height:auto;display:block;border-radius:11px}
.nm{font-size:12px;font-weight:700;margin-top:5px;min-height:30px;color:var(--tx)}
.ed,.ad{position:absolute;top:5px;background:var(--card);color:var(--tx);border-radius:50%;width:28px;height:28px;padding:0;margin:0;font-size:14px;box-shadow:0 2px 0 var(--bd)}
.ed{right:5px}.ad{left:5px}
.ad.in{background:var(--ac);color:var(--act);font-weight:800}
.pl{outline:3px solid var(--ac);outline-offset:1px}
.chip{background:var(--chip);color:var(--chipt);padding:7px 12px;font-size:13px;box-shadow:0 2px 0 var(--sh)}
.chip.a{background:var(--ac);color:var(--act);box-shadow:0 2px 0 var(--acs)}
.ar{display:flex;justify-content:space-between;align-items:center;background:var(--chip);color:var(--tx);border-radius:14px;padding:2px 4px 2px 12px;margin:5px 0;font-size:14px;font-weight:700;text-align:left}
.ar button{padding:6px 11px;margin:2px;font-size:13px}
label{font-size:15px;font-weight:700}
.tg2{display:flex;align-items:center;justify-content:center;gap:12px;margin:10px 0;font-weight:800;font-size:16px}
.sl{position:relative;width:58px;height:32px;display:inline-block}
.sl input{opacity:0;width:0;height:0}
.sl span{position:absolute;top:0;left:0;right:0;bottom:0;background:var(--cell);border-radius:999px;transition:.2s;box-shadow:inset 0 0 0 2px var(--bd)}
.sl span:before{content:"";position:absolute;width:24px;height:24px;left:4px;top:4px;background:#fff;border-radius:50%;transition:.2s;box-shadow:0 2px 3px #0004}
.sl input:checked+span{background:var(--ac)}
.sl input:checked+span:before{transform:translateX(26px)}
.ipbox{font-size:34px;font-weight:900;letter-spacing:1px;color:var(--tx);background:var(--chip);border-radius:18px;padding:10px;margin:8px 0}
.steps{text-align:left;font-size:14px;line-height:1.55;margin:6px 4px}
#q{width:92%;margin-bottom:8px}
.hint{font-size:13px;color:var(--mut);margin:4px 0 8px;line-height:1.4}
.foot{font-size:13px;color:var(--mut);margin-top:16px;font-weight:700}
#toast{position:fixed;bottom:16px;left:50%;transform:translateX(-50%);background:var(--ac);color:var(--act);font-weight:700;padding:12px 18px;border-radius:999px;display:none;z-index:9;max-width:86vw;font-size:15px;box-shadow:0 4px 0 #0003}
#toast.bad{background:#ff5252;color:#fff}
</style></head><body>
<div class=hd><div class=wm>Amne<span class=y>x</span>o<span class=in>.in</span></div><svg class=swoosh viewBox="0 0 300 14" preserveAspectRatio="none"><path d="M3 12 Q150 -3 297 8 Q150 5 3 12Z" fill="#ffc400"/></svg><div class=tg><i></i>IMAGINE <b>●</b> CREATE <b>●</b> INNOVATE<i></i></div><div class=pill>✨ KEYCHAIN STUDIO ✨</div></div>

<div class=box><h3>🎨 Pick Your Style</h3>
<div class=hint>Tap a theme to switch instantly. Your choice is remembered.</div>
<div id=themes></div>
</div>

<div class=box id=edit><h3>✏️ Pixel Studio</h3>
<div class=hint>Tap the squares to draw, add a frame, repeat, then upload your own animation.</div>
<div id=g></div>
<button onclick="add()">Add Frame</button>
<button onclick="clr()">Clear</button>
<button onclick="del()">Undo Last</button>
<p>Frames: <span id=n>0</span></p>
Speed (ms): <input id=sp type=range min=50 max=1000 value=200><br>
<button class=b onclick="up()">⬆️ Upload to Keychain</button>
<button onclick="addCustom()">➕ Add to Auto Play</button>
</div>

<div class=box><h3>💬 Scrolling Text</h3>
<input type=text id=tx placeholder="Type something cool…" maxlength=60><br>
Speed: <input id=ts type=range min=20 max=300 value=80><br>
<button class=b onclick="sendText()">Send to Keychain</button>
</div>

<div class=box><h3>☀️ Brightness</h3>
<div class=hint>Lower brightness saves battery 🔋</div>
<input id=br type=range min=0 max=15 value=3 onchange="fetch('/bright?v='+this.value)">
</div>

<div class=box id=auto><h3>🔁 Auto Play (<span id=acnt>0</span>)</h3>
<div class=hint>Tap ➕ on any animation below to build your playlist, then hit Start. They’ll play one after another! 🎬</div>
<div id=al></div>
Time per animation: <input id=adur type=range min=2 max=30 value=5 oninput="advv.textContent=adur.value+'s';saveAL()"> <span id=advv>5s</span><br>
<label><input type=checkbox id=ash onchange="saveAL()"> 🔀 Shuffle order</label><br>
<button class=b onclick="autoGo()">▶️ Start Auto Play</button>
<button onclick="alClear()">🗑 Clear List</button>
</div>

<div class=box><h3>🎞 Animation Library (150)</h3>
<div class=hint>Tap any animation to play it on your keychain ✨<br>Tap ✏️ to edit it, or ➕ to add it to Auto Play.</div>
<input type=text id=q placeholder="Search… (heart, cat, rain)" oninput="filt()"><br>
<div id=chips></div>
<p>Speed: <input id=lsp type=range min=50 max=200 value=100 oninput="lspv.textContent=(lsp.value/100)+'x'"> <span id=lspv>1x</span></p>
<button class=b onclick="rnd()">🎲 Surprise Me</button>
<div id=lib></div>
</div>

<div class=box><h3>🔑 WiFi Password</h3>
<div class=hint>Change the password of the “Keychain” WiFi (8 to 32 characters). You’ll be disconnected for a moment, then join again with the new password.<br>Forgot it? Hold the touch sensor for 10 seconds to reset it to 12345678.</div>
<input type=password id=npw placeholder="New password" maxlength=32 autocomplete=off><br>
<label><input type=checkbox onchange="npw.type=this.checked?'text':'password'"> Show password</label><br>
<button class=b onclick="chPass()">🔑 Change Password</button>
</div>

<div class=box><h3>🔄 Reset</h3>
<div class=hint>Restore factory settings: heart animation, text “HELLO”, brightness 3. Your saved playlist is cleared too. (The WiFi password stays the same.)</div>
<div id=r1><button class=rd onclick="r1.hidden=true;r2.hidden=false">🔄 Reset Everything</button></div>
<div id=r2 hidden>Are you sure?<br><button class=rd onclick="doReset()">Yes, reset</button><button onclick="r2.hidden=true;r1.hidden=false">No, keep it</button></div>
</div>
<div class=box><h3>👆 Touch Sensor</h3>
<div class=tg2><span id=tsl>Touch sensor: ON</span><label class=sl><input type=checkbox id=tch checked onchange="setTouch(this.checked)"><span></span></label></div>
<div class=hint>Switch it OFF if you don’t want a touch to change the animation (for example inside a bag or pocket).</div>
<div class=steps><b>Tap</b> → next animation (when ON)<br><b>Hold 10 seconds</b> → factory reset. The WiFi password goes back to 12345678 and the WiFi address is shown on the screen. This works even when the switch is OFF, so you can never get locked out.</div>
</div>

<div class=box><h3>📶 How to Connect</h3>
<div class=steps>1. Open WiFi settings and join <b>Keychain</b> (password <b>12345678</b>, or the one you set)<br>2. A sign-in page may pop up. Tap it. If not, open Safari or Chrome and type this address:</div>
<div class=ipbox id=ipb>10.0.0.1</div>
<button class=b onclick="cp()">📋 Copy Address</button>
<div class=hint>Also works: keychain.local<br>📱 iPhone: if the pop-up looks odd, tap Cancel → “Use Without Internet”, then open Safari.<br>🤖 Android: if it asks to keep WiFi without internet, tap Yes.</div>
</div>
<div class=foot><b>Amnexo.in</b><br>Made by Aman Verma</div>

<div id=toast></div>
)HTML";

const char PAGE_B[] PROGMEM = R"HTML(
<script>
const NOCON='❌ Can’t reach the keychain. Is your phone connected to the “Keychain” WiFi?';
let cur=Array(8).fill(0),frames=[];
const g=document.getElementById('g');
function toast(m,bad,ms){const t=document.getElementById('toast');t.textContent=m;t.className=bad?'bad':'';t.style.display='block';clearTimeout(toast.h);toast.h=setTimeout(()=>t.style.display='none',ms||2600)}
function draw(){g.innerHTML='';
 for(let r=0;r<8;r++)for(let c=0;c<8;c++){
  let d=document.createElement('div');
  d.className='c'+(((cur[r]>>(7-c))&1)?' on':'');
  d.onclick=()=>{cur[r]^=(1<<(7-c));draw()};
  g.appendChild(d);}
 document.getElementById('n').textContent=frames.length;}
function add(){frames.push(cur.slice());draw()}
function clr(){cur.fill(0);draw()}
function del(){frames.pop();draw()}
function F(u){ // request with a timeout so the page never gets stuck
 if(typeof AbortController==='undefined')return fetch(u);
 const c=new AbortController(),h=setTimeout(()=>c.abort(),7000);
 return fetch(u,{signal:c.signal}).then(r=>{clearTimeout(h);return r},e=>{clearTimeout(h);throw e});
}
function hexOf(fr){return fr.map(f=>f.map(b=>b.toString(16).padStart(2,'0')).join('')).join('')}
function up(){
 if(!frames.length){toast('Add at least one frame first!',1);return}
 F('/save?speed='+sp.value+'&d='+hexOf(frames)).then(r=>r.text()).then(m=>toast('✅ '+m)).catch(()=>toast(NOCON,1));}
function sendText(){
 F('/text?speed='+ts.value+'&t='+encodeURIComponent(tx.value)).then(r=>r.text()).then(m=>toast('✅ '+m)).catch(()=>toast(NOCON,1));}

/* ---------- Animation Library ---------- */
const A=LIB.map(a=>{const f=[];for(let i=0;i<a[2].length;i+=16){const r=[];for(let j=0;j<8;j++)r.push(parseInt(a[2].substr(i+j*2,2),16));f.push(r)}return{n:a[0],ms:a[1],h:a[2],f:f}});
const CATS=[['All',/./],['❤️ Love',/heart|♥|love|ecg/i],['😺 Characters',/face|smile|cat|bunny|ghost|skull|invader|crab|squid|pacman|butterfly|bird|eye|look|nod|flower|dice|fish/i],['🌦 Weather',/rain|storm|snow|blizzard|sun|moon|lightning|cloud|fire|splash/i],['🔵 Motion',/ring|comet|spin|scan|ripple|pulse|wave|chase|spiral|snake|ball|clock|propeller|zigzag|equalizer|radar|tunnel|rocket|knight|stripes|matrix|arrow|chevron|plus|border|checker|loading|wifi|blocks/i]];
let busy=0,cat=0,playing=-1,T={on:'#ff2b2b',off:'#3d1212',scr:'#140808'};
const cards=[];
const lib=document.getElementById('lib');
const vis=new Set();let io=null;
try{io=new IntersectionObserver(es=>{es.forEach(e=>{const c=e.target._c;if(e.isIntersecting){vis.add(c);paint(c)}else vis.delete(c)})},{rootMargin:'150px'})}catch(e){}
A.forEach((a,i)=>{
 const d=document.createElement('div');d.className='card';
 const cv=document.createElement('canvas');cv.width=80;cv.height=80;
 const nm=document.createElement('div');nm.className='nm';nm.textContent=a.n;
 const ed=document.createElement('button');ed.className='ed';ed.textContent='✏️';
 const ab=document.createElement('button');ab.className='ad';ab.textContent='➕';ab.onclick=e=>{e.stopPropagation();togAL(i)};
 cv.onclick=nm.onclick=()=>play(i);
 ed.onclick=e=>{e.stopPropagation();edit(i)};
 d.append(cv,ed,ab,nm);lib.appendChild(d);
 const o={el:d,cv:cv,ctx:cv.getContext('2d'),a:a,i:0,nx:0,ab:ab};d._c=o;cards.push(o);if(io)io.observe(d);else vis.add(o);
});
function paint(c){
 const x=c.ctx,f=c.a.f[c.i];
 x.fillStyle=T.scr;x.fillRect(0,0,80,80);
 for(let r=0;r<8;r++)for(let k=0;k<8;k++){
  x.fillStyle=((f[r]>>(7-k))&1)?T.on:T.off;
  x.fillRect(k*10+1,r*10+1,8,8);}
}
function tick(t){
 if(!document.hidden)for(const c of vis){
  if(t>=c.nx){c.i=(c.i+1)%c.a.f.length;c.nx=t+Math.max(c.a.ms,60);paint(c)}
 }
 requestAnimationFrame(tick);
}
function filt(){
 const q=document.getElementById('q').value.toLowerCase().trim();
 cards.forEach(c=>{c.el.style.display=(c.a.n.toLowerCase().includes(q)&&CATS[cat][1].test(c.a.n))?'':'none'});
}
const chips=document.getElementById('chips');
CATS.forEach((c,i)=>{
 const b=document.createElement('button');b.className='chip'+(i==0?' a':'');b.textContent=c[0];
 b.onclick=()=>{cat=i;[...chips.children].forEach((x,j)=>x.className='chip'+(j==i?' a':''));filt()};
 chips.appendChild(b);
});
function play(i){
 if(busy)return;busy=1;
 const a=A[i];
 const ms=Math.max(30,Math.round(a.ms/(lsp.value/100)));
 toast('⏳ Sending: '+a.n);
 F('/save?speed='+ms+'&d='+a.h).then(r=>{
  if(!r.ok)throw 0;
  if(playing>=0)cards[playing].el.classList.remove('pl');
  playing=i;cards[i].el.classList.add('pl');
  toast('✅ Now playing: '+a.n);
 }).catch(()=>toast(NOCON,1)).then(()=>{busy=0});
}
function rnd(){
 const v=cards.map((c,i)=>i).filter(i=>cards[i].el.style.display!=='none');
 if(v.length)play(v[Math.floor(Math.random()*v.length)]);
}
function edit(i){
 frames=A[i].f.map(f=>f.slice());cur=frames[0].slice();
 sp.value=Math.min(1000,Math.max(50,A[i].ms));draw();
 document.getElementById('edit').scrollIntoView({behavior:'smooth'});
 toast('✏️ Opened in Pixel Studio: '+A[i].n);
}

/* ---------- Auto Play ---------- */
let AL=[];
try{AL=JSON.parse(localStorage.getItem('amx_al')||'[]')}catch(e){}
try{const s=JSON.parse(localStorage.getItem('amx_as')||'{}');if(s.d)adur.value=s.d;ash.checked=!!s.s}catch(e){}
function saveAL(){try{localStorage.setItem('amx_al',JSON.stringify(AL));localStorage.setItem('amx_as',JSON.stringify({d:adur.value,s:ash.checked}))}catch(e){}}
function renderAL(){
 const box=document.getElementById('al');box.innerHTML='';
 if(!AL.length)box.innerHTML='<div class=hint>Your playlist is empty. Tap ➕ on an animation below.</div>';
 AL.forEach((a,i)=>{
  const r=document.createElement('div');r.className='ar';
  const s=document.createElement('span');s.textContent=(i+1)+'. '+a.n;
  const w=document.createElement('span');
  const u=document.createElement('button');u.textContent='▲';u.onclick=()=>{if(i>0){[AL[i-1],AL[i]]=[AL[i],AL[i-1]];renderAL()}};
  const x=document.createElement('button');x.textContent='✖';x.onclick=()=>{AL.splice(i,1);renderAL()};
  w.append(u,x);r.append(s,w);box.appendChild(r);});
 cards.forEach((c,i)=>{const on=AL.some(a=>a.k===i);c.ab.textContent=on?'✓':'➕';c.ab.className='ad'+(on?' in':'')});
 document.getElementById('acnt').textContent=AL.length;
 advv.textContent=adur.value+'s';
 saveAL();
}
function togAL(i){
 const j=AL.findIndex(a=>a.k===i);
 if(j>=0){AL.splice(j,1);renderAL();toast('➖ Removed: '+A[i].n);return}
 if(AL.length>=16){toast('You can add up to 16 animations',1);return}
 AL.push({n:A[i].n,ms:A[i].ms,h:A[i].h,k:i});renderAL();toast('➕ Added to Auto Play ('+AL.length+')');
}
function addCustom(){
 if(!frames.length){toast('Add at least one frame first!',1);return}
 if(AL.length>=16){toast('You can add up to 16 animations',1);return}
 AL.push({n:'My Animation',ms:+sp.value,h:hexOf(frames),k:-1});renderAL();toast('➕ Your animation was added ('+AL.length+')');
}
function alClear(){AL=[];renderAL()}
async function autoGo(){
 if(!AL.length){toast('Add some animations first (tap ➕)',1);return}
 try{
  toast('⏳ Sending playlist to your keychain…');
  for(let i=0;i<AL.length;i++){const r=await F('/pl?i='+i+'&speed='+AL[i].ms+'&d='+AL[i].h);if(!r.ok)throw 0}
  const r=await F('/auto?n='+AL.length+'&dur='+adur.value+'&sh='+(ash.checked?1:0));if(!r.ok)throw 0;
  if(playing>=0){cards[playing].el.classList.remove('pl');playing=-1}
  toast('✅ Auto Play is on! '+AL.length+' animations, one after another');
 }catch(e){toast(NOCON,1)}
}
function doReset(){
 F('/reset').then(r=>{if(!r.ok)throw 0;
  frames=[];cur.fill(0);sp.value=200;ts.value=80;tx.value='';br.value=3;lsp.value=100;lspv.textContent='1x';q.value='';cat=0;
  [...chips.children].forEach((x,j)=>x.className='chip'+(j==0?' a':''));filt();
  if(playing>=0){cards[playing].el.classList.remove('pl');playing=-1}
  AL=[];adur.value=5;ash.checked=false;renderAL();
  showTouch(true);draw();r2.hidden=true;r1.hidden=false;toast('✅ All reset! Back to the heart ❤️');
 }).catch(()=>toast(NOCON,1));
}

/* ---------- Touch sensor switch ---------- */
function showTouch(on){tch.checked=on;tsl.textContent='Touch sensor: '+(on?'ON':'OFF')}
function setTouch(on){
 showTouch(on);
 F('/touch?on='+(on?1:0)).then(r=>{if(!r.ok)throw 0;toast(on?'👆 Touch sensor is ON':'🚫 Touch sensor is OFF. Taps do nothing now.')}).catch(()=>{showTouch(!on);toast(NOCON,1)});
}

/* ---------- WiFi password ---------- */
function chPass(){
 const v=npw.value;
 if(v.length<8||v.length>32){toast('Password must be 8 to 32 characters',1);return}
 F('/pass?p='+encodeURIComponent(v)).then(r=>{if(!r.ok)throw 0;npw.value='';toast('✅ Password changed! Now join “Keychain” again with your new password.',0,7000)}).catch(()=>toast(NOCON,1));
}

/* ---------- Copy address ---------- */
function cp(){
 const t='http://10.0.0.1',ok=()=>toast('📋 Copied: '+t);
 try{if(navigator.clipboard&&window.isSecureContext){navigator.clipboard.writeText(t).then(ok,()=>toast('Address: '+t));return}}catch(e){}
 const a=document.createElement('textarea');a.value=t;a.style.cssText='position:fixed;opacity:0;top:0';document.body.appendChild(a);a.focus();a.select();try{a.setSelectionRange(0,99)}catch(e){}
 try{document.execCommand('copy');ok()}catch(e){toast('Address: '+t)}
 document.body.removeChild(a);
}

/* ---------- Themes ---------- */
const THEMES=[['honey','🍯','Honey','Classic','#fff6dc','#ffc400'],['sakura','🌸','Sakura','Girly','#ffeef4','#ec4899'],['lavender','🦋','Lavender','Girly','#f3edff','#8b5cf6'],['peach','🍑','Peach','Girly','#fff0e6','#ef5b3a'],['unicorn','🦄','Unicorn','Girly','#e9fbf4','#d946ef'],['ocean','🌊','Ocean','Boyish','#e6f4ff','#0284c7'],['forest','🌲','Forest','Boyish','#0f1f17','#34d399'],['neon','🎮','Neon','Cool','#0a0a14','#22ff9c'],['midnight','🌌','Midnight','Cool','#0b1220','#60a5fa'],['lava','🔥','Lava','Cool','#1a0d0a','#ff6a1a']];
const themes=document.getElementById('themes');
THEMES.forEach(t=>{
 const b=document.createElement('button');b.className='sw';b.dataset.k=t[0];
 b.innerHTML='<i style="background:linear-gradient(135deg,'+t[4]+' 50%,'+t[5]+' 50%)">'+t[1]+'</i>'+t[2]+'<small>'+t[3]+'</small>';
 b.onclick=()=>{setTheme(t[0]);toast(t[1]+' '+t[2]+' theme on!')};
 themes.appendChild(b);
});
function setTheme(k){
 document.documentElement.setAttribute('data-t',k);
 const s=getComputedStyle(document.documentElement);
 T={on:s.getPropertyValue('--led').trim(),off:s.getPropertyValue('--loff').trim(),scr:s.getPropertyValue('--scr').trim()};
 try{localStorage.setItem('amx_t',k)}catch(e){}
 [...themes.children].forEach(b=>b.classList.toggle('on',b.dataset.k===k));
 vis.forEach(paint);
}
let k0='honey';try{k0=localStorage.getItem('amx_t')||'honey'}catch(e){}
if(!THEMES.some(t=>t[0]===k0))k0='honey';
setTheme(k0);
renderAL();
draw();requestAnimationFrame(tick);
F('/touch').then(r=>r.text()).then(v=>showTouch(v.trim()!=='0')).catch(()=>{});
</script></body></html>
)HTML";

void buildText() {
  textLen = 0;
  for (unsigned i = 0; i < text.length() && textLen < 580; i++) {
    uint8_t buf[8];
    uint8_t w = mx.getChar((uint8_t)text[i], 8, buf);
    for (uint8_t j = 0; j < w && textLen < 598; j++) textCols[textLen++] = buf[j];
    textCols[textLen++] = 0;  // gap between letters
  }
  scrollPos = -8;
}

void showFrame(uint8_t i) {
  for (uint8_t r = 0; r < 8; r++) mx.setRow(r, frames[i][r]);
}

void drawText() {
  for (uint8_t d = 0; d < 8; d++) {
    int idx = scrollPos + (7 - d);
    mx.setColumn(d, (idx >= 0 && idx < textLen) ? textCols[idx] : 0);
  }
  scrollPos++;
  if (scrollPos > textLen) scrollPos = -8;
}

void nextAuto() {
  plStart = millis();
  plFrame = 0;
  if (plCount <= 1) return;
  if (plShuffle) { uint8_t k; do { k = random(plCount); } while (k == plCur); plCur = k; }
  else plCur = (plCur + 1) % plCount;
}

void autoStep() {
  uint8_t n = plLen[plCur];
  if (n < 1) { nextAuto(); return; }
  for (uint8_t r = 0; r < 8; r++) mx.setRow(r, pl[plCur][plFrame][r]);
  plFrame++;
  if (plFrame >= n) {
    plFrame = 0;
    if (millis() - plStart >= (uint32_t)plDur * 1000UL) nextAuto();   // time is up, move to the next animation
  }
}

void endBoot() {             // stop the power-on address message, go back to the saved mode
  if (!bootShow) return;
  bootShow = false;
  text = bootSaved;
  buildText();
  curFrame = 0;
  plStart = millis();
}

void sendPage() {            // page + animation library in ONE response (faster, more reliable)
  server.sendHeader("Cache-Control", "max-age=600");
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "text/html; charset=utf-8", "");
  server.sendContent_P(PAGE);
  server.sendContent("<script>");
  server.sendContent_P(LIBJS);
  server.sendContent("</script>");
  server.sendContent_P(PAGE_B);
  server.sendContent("");
}

void redirectHome() {        // any unknown address (also phone "internet check" pages) -> our page
  server.sendHeader("Location", "http://10.0.0.1/", true);
  server.send(302, "text/plain", "");
}

void handleSave() {
  endBoot();
  saveDue = 0;
  String d = server.arg("d");
  int n = d.length() / 16;
  if (n < 1) { server.send(400, "text/plain", "No frames!"); return; }
  if (n > 32) n = 32;
  speedMs = constrain(server.arg("speed").toInt(), 30, 2000);
  for (int i = 0; i < n; i++)
    for (int j = 0; j < 8; j++)
      frames[i][j] = strtol(d.substring(i * 16 + j * 2, i * 16 + j * 2 + 2).c_str(), NULL, 16);
  nFrames = n; curFrame = 0; mode = 0;
  prefs.putBytes("f", frames, n * 8);
  prefs.putUChar("n", n);
  prefs.putUShort("s", speedMs);
  prefs.putUChar("m", 0);
  server.send(200, "text/plain", "Animation saved!");
}

void handleText() {
  endBoot();
  saveDue = 0;
  text = server.arg("t");
  if (text.length() == 0) text = " ";
  if (text.length() > 60) text = text.substring(0, 60);
  textSpeed = constrain(server.arg("speed").toInt(), 20, 400);
  mode = 1;
  buildText();
  prefs.putString("t", text);
  prefs.putUShort("ts", textSpeed);
  prefs.putUChar("m", 1);
  server.send(200, "text/plain", "Text saved!");
}

void handleBright() {
  bright = constrain(server.arg("v").toInt(), 0, 15);
  mx.control(MD_MAX72XX::INTENSITY, bright);
  prefs.putUChar("b", bright);
  server.send(200, "text/plain", "OK");
}

void handlePl() {           // save one animation into the playlist
  int i = server.arg("i").toInt();
  String d = server.arg("d");
  int n = d.length() / 16;
  if (i < 0 || i >= PL_MAX || n < 1) { server.send(400, "text/plain", "bad"); return; }
  if (n > 32) n = 32;
  uint16_t ms = constrain(server.arg("speed").toInt(), 30, 2000);
  uint8_t buf[3 + 256];
  buf[0] = n; buf[1] = ms & 0xFF; buf[2] = ms >> 8;
  for (int j = 0; j < n * 8; j++)
    buf[3 + j] = strtol(d.substring(j * 2, j * 2 + 2).c_str(), NULL, 16);
  memcpy(pl[i], buf + 3, n * 8);
  plLen[i] = n; plMs[i] = ms;
  prefs.putBytes(("p" + String(i)).c_str(), buf, 3 + n * 8);
  server.send(200, "text/plain", "ok");
}

void handleAuto() {         // start Auto Play
  endBoot();
  saveDue = 0;
  int n = constrain(server.arg("n").toInt(), 0, PL_MAX);
  if (n < 1) { server.send(400, "text/plain", "List is empty"); return; }
  plCount = n;
  plDur = constrain(server.arg("dur").toInt(), 1, 120);
  plShuffle = server.arg("sh").toInt() ? 1 : 0;
  plCur = 0; plFrame = 0; plStart = millis();
  mode = 2;
  prefs.putUChar("pn", plCount);
  prefs.putUChar("pd", plDur);
  prefs.putUChar("ps", plShuffle);
  prefs.putUChar("m", 2);
  server.send(200, "text/plain", "Auto ON");
}

void factoryReset(bool full) {   // full = also forget the WiFi password and restart
  endBoot();
  String keep = full ? String("") : prefs.getString("pw", "");
  prefs.clear();                       // erase everything saved
  if (keep.length() >= 8) prefs.putString("pw", keep);
  mode = 0; speedMs = 200; textSpeed = 80; bright = 3; text = "HELLO";
  uint8_t heart[8] = {0x00,0x66,0xFF,0xFF,0xFF,0x7E,0x3C,0x18};
  memcpy(frames[0], heart, 8);
  nFrames = 1; curFrame = 0; libIdx = 0; saveDue = 0; touchOn = true;
  plCount = 0; plCur = 0; plFrame = 0; plDur = 5; plShuffle = 0;
  mx.control(MD_MAX72XX::INTENSITY, bright);
  buildText();
  if (full) {                          // blink, then restart: the WiFi address is shown after restart
    for (uint8_t i = 0; i < 6; i++) {
      for (uint8_t r = 0; r < 8; r++) mx.setRow(r, (i % 2) ? 0x00 : 0xFF);
      delay(150);
    }
    ESP.restart();
  }
}

void handleReset() {         // from the web page: keeps the WiFi password
  factoryReset(false);
  server.send(200, "text/plain", "Reset done");
}

void handlePass() {          // change the WiFi password
  String p = server.arg("p");
  if (p.length() < 8 || p.length() > 32) { server.send(400, "text/plain", "Password must be 8 to 32 characters"); return; }
  prefs.putString("pw", p);
  server.send(200, "text/plain", "Password changed");
  restartAt = millis() + 1500;         // restart so the new password is used
}

void handleTouch() {         // touch tap ON/OFF (no argument = just tell the current state)
  if (server.hasArg("on")) {
    touchOn = server.arg("on").toInt() != 0;
    prefs.putUChar("te", touchOn ? 1 : 0);
  }
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "text/plain", touchOn ? "1" : "0");
}

static uint8_t hv(char c) { return c <= '9' ? c - '0' : (c | 0x20) - 'a' + 10; }

bool libLoad(int idx) {      // read library animation number idx out of the library text above
  const char* p = strstr(LIBJS, "=[\n");
  if (!p) return false;
  p += 3;
  for (int i = 0; i <= idx; i++) {
    p = strstr(p, "[\"");
    if (!p) return false;
    if (i == idx) break;
    p = strstr(p, "\"]");
    if (!p) return false;
    p += 2;
  }
  p += 2;                              // skip ["
  p = strchr(p, '"');                  // end of the name
  if (!p || p[1] != ',') return false;
  p += 2;
  uint16_t ms = atoi(p);
  p = strchr(p, '"');                  // start of the frames
  if (!p) return false;
  p++;
  uint8_t n = 0;
  while (n < 32 && p[0] && p[0] != '"' && p[1]) {
    for (uint8_t j = 0; j < 8; j++) { frames[n][j] = (hv(p[0]) << 4) | hv(p[1]); p += 2; }
    n++;
  }
  if (n < 1) return false;
  nFrames = n;
  speedMs = ms < 30 ? 30 : ms;
  return true;
}

void saveCurrent() {         // remember the animation chosen with the touch sensor
  saveDue = 0;
  prefs.putBytes("f", frames, nFrames * 8);
  prefs.putUChar("n", nFrames);
  prefs.putUShort("s", speedMs);
  prefs.putUChar("m", 0);
  prefs.putUChar("li", libIdx);
}

void onTap() {               // one tap = next animation
  endBoot();
  if (mode == 2 && plCount > 1) { nextAuto(); return; }   // Auto Play: skip to the next one
  libIdx = (libIdx + 1) % LIB_COUNT;
  if (libLoad(libIdx)) { mode = 0; curFrame = 0; saveDue = millis() + 3000; }
}

void touchLoop() {
  static bool lastRaw = false, stable = false;
  static uint32_t changedAt = 0, downAt = 0, lastDraw = 0;
  bool raw = (digitalRead(TOUCH_PIN) == TOUCH_ACTIVE);
  if (raw != lastRaw) { lastRaw = raw; changedAt = millis(); }
  if (raw != stable && millis() - changedAt >= 30) {       // 30 ms debounce
    stable = raw;
    if (stable) downAt = millis();
    else {
      uint32_t held = millis() - downAt;
      touchBusy = false;
      if (held < HOLD_SHOW_MS && touchOn) onTap();         // short touch = tap (only if touch is ON)
    }
  }
  if (stable) {
    uint32_t held = millis() - downAt;
    if (held >= HOLD_SHOW_MS) {
      touchBusy = true;                                    // pause the animation, show progress
      if (millis() - lastDraw > 80) {
        lastDraw = millis();
        uint8_t cols = (held - HOLD_SHOW_MS) * 8UL / (HOLD_RESET_MS - HOLD_SHOW_MS);
        if (cols > 8) cols = 8;
        uint8_t mask = (cols >= 8) ? 0xFF : (uint8_t)(0xFF << (8 - cols));
        for (uint8_t r = 0; r < 8; r++) mx.setRow(r, mask);
      }
      if (held >= HOLD_RESET_MS) factoryReset(true);       // 10 s = factory reset + restart
    }
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(TOUCH_PIN, INPUT);
  mx.begin();
  prefs.begin("anim", false);

  bright = prefs.getUChar("b", 3);
  mx.control(MD_MAX72XX::INTENSITY, bright);
  mx.clear();

  mode = prefs.getUChar("m", 0);
  text = prefs.getString("t", "HELLO");
  textSpeed = prefs.getUShort("ts", 80);
  speedMs = prefs.getUShort("s", 200);
  nFrames = prefs.getUChar("n", 0);
  libIdx = prefs.getUChar("li", 0);
  if (libIdx >= LIB_COUNT) libIdx = 0;
  wifiPass = prefs.getString("pw", "12345678");
  if (wifiPass.length() < 8) wifiPass = "12345678";
  touchOn = prefs.getUChar("te", 1) != 0;

  if (nFrames > 0 && nFrames <= 32) {
    prefs.getBytes("f", frames, nFrames * 8);
  } else {
    uint8_t heart[8] = {0x00,0x66,0xFF,0xFF,0xFF,0x7E,0x3C,0x18};
    memcpy(frames[0], heart, 8);
    nFrames = 1;
  }
  // load the saved playlist back
  plCount = prefs.getUChar("pn", 0);
  if (plCount > PL_MAX) plCount = 0;
  plDur = prefs.getUChar("pd", 5);
  plShuffle = prefs.getUChar("ps", 0);
  for (uint8_t i = 0; i < plCount; i++) {
    uint8_t buf[3 + 256];
    size_t got = prefs.getBytes(("p" + String(i)).c_str(), buf, sizeof(buf));
    plLen[i] = 0;
    if (got >= 3 && buf[0] >= 1 && buf[0] <= 32 && got >= (size_t)(3 + buf[0] * 8)) {
      plLen[i] = buf[0];
      plMs[i] = buf[1] | (buf[2] << 8);
      memcpy(pl[i], buf + 3, buf[0] * 8);
    }
  }
  if (mode == 2 && plCount == 0) mode = 0;
  plStart = millis();
  bootSaved = text;                       // show the address once so anyone can open the page
  text = "WiFi Keychain   Open 10.0.0.1";
  buildText();
  bootShow = true;

  // WiFi hotspot (SuperMini fix)
  WiFi.mode(WIFI_AP);
  WiFi.setSleep(false);                    // no WiFi power-saving = much faster response
  WiFi.setTxPower(WIFI_POWER_8_5dBm);      // BEFORE softAP
  WiFi.softAPConfig(apIP, apIP, IPAddress(255, 255, 255, 0));
  WiFi.softAP("Keychain", wifiPass.c_str(), 1, 0, 4);   // name, password, channel 1, visible, 4 phones max
  delay(300);
  Serial.println(WiFi.softAPIP());

  dns.setErrorReplyCode(DNSReplyCode::NoError);
  dns.start(53, "*", apIP);                // every web address points to the keychain
  if (MDNS.begin("keychain")) MDNS.addService("http", "tcp", 80);   // http://keychain.local

  server.on("/", sendPage);
  server.on("/favicon.ico", []() { server.send(204, "text/plain", ""); });
  server.on("/save", handleSave);
  server.on("/text", handleText);
  server.on("/bright", handleBright);
  server.on("/reset", handleReset);
  server.on("/pl", handlePl);
  server.on("/auto", handleAuto);
  server.on("/pass", handlePass);
  server.on("/touch", handleTouch);
  server.onNotFound(redirectHome);         // phone sign-in / internet-check pages open our page
  server.begin();
}

void loop() {
  dns.processNextRequest();
  server.handleClient();
  touchLoop();
  if (restartAt && (int32_t)(millis() - restartAt) >= 0) ESP.restart();
  if (saveDue && (int32_t)(millis() - saveDue) >= 0) saveCurrent();
  static uint32_t last = 0;
  uint16_t gap = bootShow ? 60 : (mode == 0) ? speedMs : (mode == 1) ? textSpeed : plMs[plCur];
  if (!touchBusy && millis() - last >= gap) {
    last = millis();
    if (bootShow) {
      drawText();
      if (scrollPos == -8) endBoot();      // address message finished once
    } else if (mode == 0) {
      showFrame(curFrame);
      curFrame = (curFrame + 1) % nFrames;
    } else if (mode == 1) {
      drawText();
    } else {
      autoStep();
    }
  }
}
