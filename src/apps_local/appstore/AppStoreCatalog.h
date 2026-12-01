#pragma once

#include <cstddef>
#include <cstdint>

#include "ResourcePacks.generated.h"

enum class StoreCategory : uint8_t {
  All = 0,
  Games = 1,
  Apps = 2,
  Languages = 3,  // interface language packs
  Resources = 4,  // microSD content packs (StoreItem::resources)
  Count
};

struct StoreItem {
  const char* id;          // e.g. "dice"
  const char* name;        // e.g. "DICE"
  const char* viName;      // e.g. "Xúc xắc 3D"
  const char* desc;        // English description
  const char* viDesc;      // Vietnamese description
  StoreCategory category;  // Games or Apps
  const char* folder;      // "/games" or "/apps"
  const char* filename;    // "dice.elf"
  size_t sizeBytes;        // size in bytes (progress fallback when the server sends none)
  const char* sizeStr;     // "4.7 KB"
  // A built-in app shipped as a native module (its original source, see
  // tools_local/native_modules): fetched from modules/<firmware ABI>/ and
  // flagged for update when the card holds a build for another firmware.
  bool module = false;
  // FORK CHANGE: an upstream 2.0 interface language pack (/languages/*.cplang).
  // Published with the modules of each firmware build (its string keys change
  // with the firmware); needed, and refreshed after every firmware update, when
  // the saved interface language uses it. Requires module = true for the URL.
  bool languagePack = false;
  // FORK CHANGE: microSD content an app reads at run time (PET / Reading Quest /
  // Intercept artwork, the Noto Serif reading font). Several files, each checked
  // against the size and SHA-256 the firmware carries; folder is where they go.
  const ResourcePack* resources = nullptr;
};

// Only apps with no built-in copy are listed. A small host-API plugin named
// like a built-in would replace it on the shelf with a lesser version, so a
// built-in app appears here only once it ships as a native module.
inline const StoreItem kStoreItems[] = {
  {
    "2048", "2048", "2048",
    "Number tile puzzle", "Trò chơi ghép ô số 2048",
    StoreCategory::Games, "/games", "2048.elf", 95648, "93.4 KB", true
  },
  {
    "minesweeper", "MINESWEEPER", "Dò Mìn",
    "Classic grid minefield", "Trò chơi dò mìn kinh điển",
    StoreCategory::Games, "/games", "minesweeper.elf", 130180, "127.1 KB", true
  },
  {
    "picross", "PICROSS", "Picross",
    "Nonogram logic picture", "Tranh giải đố số Nonogram",
    StoreCategory::Games, "/games", "picross.elf", 173884, "169.8 KB", true
  },
  {
    "sudoku", "SUDOKU", "Sudoku",
    "Number logic grid puzzle", "Giải đố điền số Sudoku",
    StoreCategory::Games, "/games", "sudoku.elf", 128928, "125.9 KB", true
  },
  {
    "wordle", "WORDLE", "Đoán Từ",
    "5-letter word puzzle", "Trò chơi đoán từ 5 chữ cái",
    StoreCategory::Games, "/games", "wordle.elf", 267500, "261.2 KB", true
  },
  {
    "connectfour", "CONNECT FOUR", "Nối 4 Điểm",
    "Drop & connect 4 discs", "Cờ nối 4 điểm đối kháng",
    StoreCategory::Games, "/games", "connectfour.elf", 117388, "114.6 KB", true
  },
  {
    "checkers", "CHECKERS", "Cờ Đam",
    "Draughts board game", "Cờ đam quốc tế truyền thống",
    StoreCategory::Games, "/games", "checkers.elf", 191740, "187.2 KB", true
  },
  {
    "battleship", "BATTLESHIP", "Bắn Tàu",
    "Naval fleet combat", "Bắn tàu chiến hải quân",
    StoreCategory::Games, "/games", "battleship.elf", 120812, "118.0 KB", true
  },
  {
    "othello", "OTHELLO", "Cờ Lật",
    "Reversi disc-flipping", "Cờ lật Othello Reversi",
    StoreCategory::Games, "/games", "othello.elf", 134020, "130.9 KB", true
  },
  {
    "chess", "CHESS", "Cờ Vua",
    "Chess with puzzles", "Cờ vua và câu đố cờ",
    StoreCategory::Games, "/games", "chess.elf", 285160, "278.5 KB", true
  },
  {
    "go", "GO", "Cờ Vây",
    "The board game Go", "Cờ vây",
    StoreCategory::Games, "/games", "go.elf", 256568, "250.6 KB", true
  },
  {
    "theintercept", "THE INTERCEPT", "The Intercept",
    "Decode the intercepted message", "Giải mã thông điệp",
    StoreCategory::Games, "/games", "theintercept.elf", 96720, "94.5 KB", true
  },
  {
    "solitaire", "SOLITAIRE", "Xếp Bài",
    "Klondike solitaire", "Xếp bài Solitaire",
    StoreCategory::Games, "/games", "solitaire.elf", 152520, "148.9 KB", true
  },
  {
    "hearts", "HEARTS", "Bài Hearts",
    "Card game Hearts", "Đánh bài Hearts",
    StoreCategory::Games, "/games", "hearts.elf", 140060, "136.8 KB", true
  },
  {
    "murdle", "MURDLE", "Murdle",
    "Logic murder mysteries", "Giải đố phá án",
    StoreCategory::Games, "/games", "murdle.elf", 283652, "277.0 KB", true
  },
  {
    "carnivoro", "CARNIVORO", "Carnivoro",
    "Party deduction game", "Trò chơi suy luận",
    StoreCategory::Games, "/games", "carnivoro.elf", 166100, "162.2 KB", true
  },
  {
    "pet", "PET", "Thú Cưng",
    "Virtual pet that grows as you read", "Thú cưng lớn lên theo việc đọc sách",
    StoreCategory::Apps, "/apps", "pet.elf", 419132, "409.3 KB", true
  },
  {
    "readingquest", "READING QUEST", "Hành Trình Đọc",
    "Gamified reading adventure", "Phiêu lưu nhập vai từ việc đọc sách",
    StoreCategory::Apps, "/apps", "readingquest.elf", 388608, "379.5 KB", true
  },
  {
    "habits", "HABITS", "Thói Quen",
    "Daily habit tracker", "Theo dõi thói quen hàng ngày",
    StoreCategory::Apps, "/apps", "habits.elf", 108776, "106.2 KB", true
  },
  {
    "pomodoro", "POMODORO", "Pomodoro",
    "Focus timer", "Đồng hồ tập trung Pomodoro",
    StoreCategory::Apps, "/apps", "pomodoro.elf", 103352, "100.9 KB", true
  },
  {
    "calculator", "CALCULATOR", "Máy Tính",
    "Pocket calculator", "Máy tính bỏ túi",
    StoreCategory::Apps, "/apps", "calculator.elf", 134296, "131.1 KB", true
  },
  {
    "focus", "FOCUS", "Tập Trung",
    "Projects, tasks and focus timer", "Dự án, công việc và đồng hồ tập trung",
    StoreCategory::Apps, "/apps", "focus.elf", 160332, "156.6 KB", true
  },
  {
    "instapaper", "INSTAPAPER", "Instapaper",
    "Read saved web articles", "Đọc bài viết đã lưu từ Instapaper",
    StoreCategory::Apps, "/apps", "instapaper.elf", 155568, "151.9 KB", true
  },
  {
    "connections", "CONNECTIONS", "Connections",
    "Find groups of 4 words", "Tìm nhóm 4 từ liên kết",
    StoreCategory::Games, "/games", "connections.elf", 119980, "117.2 KB", true
  },
  {
    "knucklebones", "KNUCKLEBONES", "Cờ Xương",
    "Dice placement duel", "Đấu xúc xắc chiến thuật",
    StoreCategory::Games, "/games", "knucklebones.elf", 114204, "111.5 KB", true
  },
  {
    "yahtzee", "YAHTZEE", "Yahtzee",
    "Classic dice score sheet", "Đổ xúc xắc tính điểm Yahtzee",
    StoreCategory::Games, "/games", "yahtzee.elf", 119936, "117.1 KB", true
  },
  {
    "seasalt", "SEA SALT", "Sea Salt & Paper",
    "Origami card combo game", "Trò chơi thẻ bài Origami",
    StoreCategory::Games, "/games", "seasalt.elf", 162992, "159.2 KB", true
  },
  {
    "toybattle", "TOY BATTLE", "Toy Battle",
    "Mini tactics board game", "Chiến thuật bàn cờ thu nhỏ",
    StoreCategory::Games, "/games", "toybattle.elf", 202684, "197.9 KB", true
  },
  {
    "trivia", "TRIVIA", "Đố Vui",
    "Trivia questions quiz", "Câu hỏi đố vui kiến thức",
    StoreCategory::Games, "/games", "trivia.elf", 112724, "110.1 KB", true
  },
  {
    "underhand", "UNDERHAND", "Underhand",
    "Cultist card management game", "Quản lý thẻ bài giáo phái bí ẩn",
    StoreCategory::Games, "/games", "underhand.elf", 415196, "405.5 KB", true
  },
  {
    "wavelength", "WAVELENGTH", "Wavelength",
    "Telepathic spectrum guessing game", "Đoán phổ bước sóng thần giao",
    StoreCategory::Games, "/games", "wavelength.elf", 89040, "87.0 KB", true
  },
  {
    "forehead", "FOREHEAD", "Đoán Chữ",
    "Party word guessing game", "Trò chơi đoán từ trên trán",
    StoreCategory::Games, "/games", "forehead.elf", 158744, "155.0 KB", true
  },
  {
    "insider", "INSIDER", "Kẻ Nội Gián",
    "Secret word deduction party game", "Trò chơi suy luận kẻ nội gián",
    StoreCategory::Games, "/games", "insider.elf", 100652, "98.3 KB", true
  },
  {
    "xkcd", "XKCD", "Truyện XKCD",
    "XKCD offline webcomics reader", "Đọc truyện tranh XKCD offline",
    StoreCategory::Apps, "/apps", "xkcd.elf", 114632, "111.9 KB", true
  },
  {
    "hackernews", "HACKER NEWS", "Hacker News",
    "Tech news & discussion reader", "Đọc tin tức công nghệ Hacker News",
    StoreCategory::Apps, "/apps", "hackernews.elf", 140484, "137.2 KB", true
  },
  {
    "wikipedia", "WIKIPEDIA", "Wikipedia",
    "Offline Wikipedia article reader", "Đọc bách khoa toàn thư Wikipedia",
    StoreCategory::Apps, "/apps", "wikipedia.elf", 144860, "141.5 KB", true
  },
  {
    "dice", "DICE", "Xúc Xắc",
    "3D Dice roller physics", "Đổ xúc xắc 3D mô phỏng",
    StoreCategory::Games, "/games", "dice.elf", 3152, "3.1 KB"
  },
  {
    "tictactoe", "TIC-TAC-TOE", "Cờ Caro",
    "Classic 3x3 tic-tac-toe", "Trò chơi cờ ca-rô đối kháng kinh điển",
    StoreCategory::Games, "/games", "tictactoe.elf", 130436, "127.4 KB", true
  },
  {
    "dungeon", "D&DIAGRAMS", "Mê Cung D&D",
    "64 dungeon logic puzzles", "64 câu đố hầm ngục logic D&D",
    StoreCategory::Games, "/games", "dungeon.elf", 157444, "153.8 KB", true
  },
  {
    "oneclue", "ONE CLUE", "Ô Chữ Manh Mối",
    "One-clue crossword puzzle", "Ô chữ giải đố qua một manh mối",
    StoreCategory::Games, "/games", "oneclue.elf", 142244, "138.9 KB", true
  },
  {
    "lightsout", "LIGHTS OUT", "Tắt Đèn",
    "5x5 light toggle logic puzzle", "Giải đố lật ô tắt hết đèn",
    StoreCategory::Games, "/games", "lightsout.elf", 133520, "130.4 KB", true
  },
  {
    "suguru", "SUGURU", "Suguru",
    "800 regional number logic puzzles", "800 câu đố điền số vùng logic",
    StoreCategory::Games, "/games", "suguru.elf", 230240, "224.8 KB", true
  },
  {
    "sokoban", "SOKOBAN", "Sokoban",
    "Push boxes onto goals (385 levels)", "Đẩy hộp vào đích 385 màn",
    StoreCategory::Games, "/games", "sokoban.elf", 220936, "215.8 KB", true
  },
  {
    "queens", "QUEENS", "Đặt Hậu",
    "1200 queens and star battle puzzles", "1200 câu đố đặt hậu và ngôi sao",
    StoreCategory::Games, "/games", "queens.elf", 265924, "259.7 KB", true
  },
  {
    "symboldice", "SYMBOL DICE", "Xúc Xắc Ký Hiệu",
    "Storytelling symbol dice", "Đổ xúc xắc biểu tượng phiêu lưu kỳ bí",
    StoreCategory::Games, "/games", "symboldice.elf", 130164, "127.1 KB", true
  },
  {
    "pegsolitaire", "PEG SOLITAIRE", "Nhảy Chốt",
    "Classic jump peg solitaire", "Nhảy chốt bàn cờ đơn cổ điển",
    StoreCategory::Games, "/games", "pegsolitaire.elf", 133836, "130.7 KB", true
  },
  {
    "textadv", "TEXT ADVENTURES", "Phiêu Lưu Chữ",
    "Interactive fiction with Zork I-III", "Game phiêu lưu nhập vai chữ Zork I, II, III",
    StoreCategory::Games, "/games", "textadv.elf", 461616, "450.8 KB", true
  },
  {
    "wordladder", "WORD LADDER", "Thang Từ",
    "Step-by-step word ladder puzzle", "Biến đổi từ từng bước một chữ cái",
    StoreCategory::Games, "/games", "wordladder.elf", 276516, "270.0 KB", true
  },
  {
    "diceroller", "DICE ROLLER", "Đổ Xúc Xắc RPG",
    "RPG polyhedral dice roller", "Đổ xúc xắc nhập vai d4 đến d100",
    StoreCategory::Games, "/games", "diceroller.elf", 129592, "126.6 KB", true
  },
  {
    "nonogram", "NONOGRAM", "Nonogram",
    "600 picture logic puzzles", "Tranh giải đố số ô vuông 600 màn",
    StoreCategory::Games, "/games", "nonogram.elf", 167792, "163.9 KB", true
  },
  {
    "kakuro", "KAKURO", "Kakuro",
    "600 cross sums number puzzles", "600 câu đố điền số tổng chéo",
    StoreCategory::Games, "/games", "kakuro.elf", 186976, "182.6 KB", true
  },
  {
    "bingocaller", "BINGO CALLER", "Quay Số Bingo",
    "Electronic bingo number caller", "Máy quay số gọi Bingo tự động",
    StoreCategory::Games, "/games", "bingocaller.elf", 132556, "129.4 KB", true
  },
  {
    "islandmaps", "ISLAND MAPS", "Bản Đồ Đảo",
    "Forbidden Island map generator", "Trình tạo bản đồ đảo phiêu lưu",
    StoreCategory::Games, "/games", "islandmaps.elf", 133704, "130.6 KB", true
  },
  {
    "thinkalike", "THINK ALIKE", "Đồng Điệu",
    "Party word association game", "Trò chơi liên tưởng từ nhóm",
    StoreCategory::Games, "/games", "thinkalike.elf", 135996, "132.8 KB", true
  },
  {
    "authoritytracker", "AUTHORITY TRACKER", "Theo Dõi Điểm",
    "Card game health and authority tracker", "Bộ đếm điểm máu thẻ bài",
    StoreCategory::Games, "/games", "authoritytracker.elf", 129636, "126.6 KB", true
  },
  {
    "gridgambit", "GRID GAMBIT", "Grid Gambit",
    "Tactical 4x4 chess puzzle", "Câu đố chiến thuật cờ vua 4x4",
    StoreCategory::Games, "/games", "gridgambit.elf", 142700, "139.4 KB", true
  },
  {
    "chesspuzzles", "CHESS PUZZLES", "Thế Cờ Vua",
    "2398 Lichess tactics puzzles", "2398 câu đố chiến thuật cờ Lichess",
    StoreCategory::Games, "/games", "chesspuzzles.elf", 453976, "443.3 KB", true
  },
  {
    "polyominopanic", "POLYOMINO PANIC", "Polyomino Panic",
    "Pentomino packing puzzle", "Ghép hình các khối Pentomino",
    StoreCategory::Games, "/games", "polyominopanic.elf", 133008, "129.9 KB", true
  },
  {
    "crowncrest", "CROWN & CREST", "Vương Miện & Huy Hiệu",
    "Dice push-your-luck game", "Đổ xúc xắc tích điểm may rủi",
    StoreCategory::Games, "/games", "crowncrest.elf", 230924, "225.5 KB", true
  },
  {
    "lastpiece", "LAST PIECE", "Quân Cờ Cuối",
    "Chess endgame tactical puzzle", "Câu đố tàn cuộc cờ vua độc đáo",
    StoreCategory::Games, "/games", "lastpiece.elf", 160036, "156.3 KB", true
  },
  {
    "castleduel", "CASTLE DUEL", "Pháo Thành",
    "Artillery castle duel vs AI or 2P", "Đấu đại bác phá thành 1-2 người",
    StoreCategory::Games, "/games", "castleduel.elf", 34604, "33.8 KB", true
  },
  {
    "stickylotus", "STICKY LOTUS", "Đếm Mạng MTG",
    "Commander 2-4P MTG life counter", "Bộ đếm điểm sinh mệnh Magic 2-4P",
    StoreCategory::Games, "/games", "stickylotus.elf", 81712, "79.8 KB", true
  },
  {
    "blackjack", "BLACKJACK", "Xì Dách",
    "Casino 21 card game vs dealer", "Bài 21 điểm đấu nhà cái",
    StoreCategory::Games, "/games", "blackjack.elf", 67108, "65.5 KB", true
  },
  {
    "hanoi", "TOWER OF HANOI", "Tháp Hà Nội",
    "Classic Tower of Hanoi disc puzzle", "Trò chơi xếp đĩa Tháp Hà Nội",
    StoreCategory::Games, "/games", "hanoi.elf", 61444, "60.0 KB", true
  },
  {
    "memory", "MEMORY", "Lật Hình Trí Nhớ",
    "Memory card pairs matching game", "Lật thẻ tìm cặp hình giống nhau",
    StoreCategory::Games, "/games", "memory.elf", 62392, "60.9 KB", true
  },
  {
    "codebreaker", "CODEBREAKER", "Phá Mật Mã",
    "Mastermind secret code deduction", "Đoán chuỗi ký hiệu bí mật 10 lượt",
    StoreCategory::Games, "/games", "codebreaker.elf", 63480, "62.0 KB", true
  },
  {
    "hilo", "HIGHER OR LOWER", "Cao Hay Thấp",
    "Streak card guessing game", "Đoán lá bài tiếp theo cao hay thấp",
    StoreCategory::Games, "/games", "hilo.elf", 61116, "59.7 KB", true
  },
  {
    "pocketbgg", "POCKET BGG", "Pocket BGG",
    "BoardGameGeek collection browser", "Tra cứu bộ sưu tập BoardGameGeek",
    StoreCategory::Apps, "/apps", "pocketbgg.elf", 265520, "259.3 KB", true
  },
  {
    "toyboxtools", "TOYBOX TOOLS", "Công Cụ Toybox",
    "Coin flip, decision picker & recipes", "Tung xu, vòng quay & sổ công thức",
    StoreCategory::Apps, "/apps", "toyboxtools.elf", 120120, "117.3 KB", true
  },
  {
    "handwriting", "HANDWRITING PAD", "Sổ Vẽ Tay",
    "20-page 4-style e-ink sketchbook", "Sổ phác thảo tay 4 loại bút 20 trang",
    StoreCategory::Apps, "/apps", "handwriting.elf", 23940, "23.4 KB", true
  },
  {
    "pregnancy", "PREGNANCY JOURNAL", "Nhật Ký Thai Kỳ",
    "Weekly growth guide & kick counter", "Theo dõi thai kỳ 40 tuần & đếm thai máy",
    StoreCategory::Apps, "/apps", "pregnancy.elf", 40624, "39.7 KB", true
  },
  {
    "inksalah", "INKSALAH PRAYER", "Giờ Cầu Nguyện",
    "Offline Islamic prayer times & Qibla", "Tính giờ cầu nguyện & hướng Qibla",
    StoreCategory::Apps, "/apps", "inksalah.elf", 64676, "63.2 KB", true
  },
  {
    "bookofanswers", "BOOK OF ANSWERS", "Sách Giải Đáp",
    "Ask a question, tap or tilt for answer", "Đặt câu hỏi và lật trang nhận giải đáp",
    StoreCategory::Apps, "/apps", "bookofanswers.elf", 41532, "40.6 KB", true
  },
  {
    "rxnudge", "RX NUDGE", "Nhắc Uống Thuốc",
    "Medication schedule & adherence tracker", "Quản lý lịch uống thuốc & thống kê",
    StoreCategory::Apps, "/apps", "rxnudge.elf", 200820, "196.1 KB", true
  },
  {
    "geometrytutor", "GEOMETRY TUTOR", "Gia Sư Hình Học",
    "21 interactive 7th-grade geometry lessons", "21 bài giảng & bài tập hình học sinh động",
    StoreCategory::Apps, "/apps", "geometrytutor.elf", 498112, "486.4 KB", true
  },
  {
    "sddebugger", "SD DEBUGGER", "Kiểm Tra Thẻ SD",
    "SD benchmark, free space & power probe", "Đo tốc độ thẻ nhớ SD & thông số phần cứng",
    StoreCategory::Apps, "/apps", "sddebugger.elf", 29104, "28.4 KB", true
  },
  {
    "edctools", "EDC TOOLS", "Công Cụ Bỏ Túi",
    "Bubble spirit level, unit converter & ICE", "Thước thủy IMU, đổi đơn vị & thẻ ICE",
    StoreCategory::Apps, "/apps", "edctools.elf", 34640, "33.8 KB", true
  },
  {
    "stickylab", "STICKY LAB", "Phòng Thí Nghiệm",
    "E-ink dither, refresh & sensor workbench", "Kiểm tra dither màn hình, cảm ứng & cảm biến",
    StoreCategory::Apps, "/apps", "stickylab.elf", 29436, "28.7 KB", true
  },
  {
    "weather", "STICKY TIEMPO", "Thời Tiết",
    "5-day Open-Meteo forecast & SHT40 probe", "Dự báo thời tiết 5 ngày & cảm biến phòng",
    StoreCategory::Apps, "/apps", "weather.elf", 47832, "46.7 KB", true
  },
  {
    "buseta", "BUS ETA", "Xe Buýt SG/HK",
    "Live Singapore & Hong Kong KMB bus ETAs", "Tra cứu giờ xe buýt Singapore & Hồng Kông",
    StoreCategory::Apps, "/apps", "buseta.elf", 47116, "46.0 KB", true
  },
  {
    "micronotes", "MICRONOTES", "Ghi Chú Bàn Phím",
    "BLE HID writerdeck & .txt note editor", "Soạn thảo .txt hỗ trợ bàn phím Bluetooth",
    StoreCategory::Apps, "/apps", "micronotes.elf", 30040, "29.3 KB", true
  },
  {
    "streamdeck", "STREAM DECK", "Bảng Phím Tắt USB",
    "15-key landscape USB serial macro pad", "Bảng 15 phím tắt Stream Deck qua USB Serial",
    StoreCategory::Apps, "/apps", "streamdeck.elf", 25188, "24.6 KB", true
  },
  {
    "lang-vi", "VIETNAMESE", "Tiếng Việt",
    "Vietnamese interface language", "Gói ngôn ngữ giao diện tiếng Việt",
    StoreCategory::Languages, "/languages", "vi.cplang", 426243, "416.3 KB", true, true
  },
  {
    "lang-ar", "ARABIC", "Tiếng Ả Rập",
    "Arabic interface language", "Gói ngôn ngữ giao diện tiếng Ả Rập",
    StoreCategory::Languages, "/languages", "ar.cplang", 451763, "441.2 KB", true, true
  },
  {
    "lang-az", "AZERBAIJANI", "Tiếng Azerbaijan",
    "Azerbaijani interface language", "Gói ngôn ngữ giao diện tiếng Azerbaijan",
    StoreCategory::Languages, "/languages", "az.cplang", 380279, "371.4 KB", true, true
  },
  {
    "lang-be", "BELARUSIAN", "Tiếng Belarus",
    "Belarusian interface language", "Gói ngôn ngữ giao diện tiếng Belarus",
    StoreCategory::Languages, "/languages", "be.cplang", 529743, "517.3 KB", true, true
  },
  {
    "lang-bs", "BOSNIAN", "Tiếng Bosnia",
    "Bosnian interface language", "Gói ngôn ngữ giao diện tiếng Bosnia",
    StoreCategory::Languages, "/languages", "bs.cplang", 339478, "331.5 KB", true, true
  },
  {
    "lang-bg", "BULGARIAN", "Tiếng Bulgaria",
    "Bulgarian interface language", "Gói ngôn ngữ giao diện tiếng Bulgaria",
    StoreCategory::Languages, "/languages", "bg.cplang", 549454, "536.6 KB", true, true
  },
  {
    "lang-ca", "CATALAN", "Tiếng Catalunya",
    "Catalan interface language", "Gói ngôn ngữ giao diện tiếng Catalunya",
    StoreCategory::Languages, "/languages", "ca.cplang", 360555, "352.1 KB", true, true
  },
  {
    "lang-zh-cn", "CHINESE (SIMPLIFIED)", "Tiếng Trung (Giản thể)",
    "Simplified Chinese interface language", "Gói ngôn ngữ giao diện tiếng Trung giản thể",
    StoreCategory::Languages, "/languages", "zh-CN.cplang", 321171, "313.6 KB", true, true
  },
  {
    "lang-zh-tw", "CHINESE (TRADITIONAL)", "Tiếng Trung (Phồn thể)",
    "Traditional Chinese interface language", "Gói ngôn ngữ giao diện tiếng Trung phồn thể",
    StoreCategory::Languages, "/languages", "zh-TW.cplang", 321313, "313.8 KB", true, true
  },
  {
    "lang-cs", "CZECH", "Tiếng Séc",
    "Czech interface language", "Gói ngôn ngữ giao diện tiếng Séc",
    StoreCategory::Languages, "/languages", "cs.cplang", 353863, "345.6 KB", true, true
  },
  {
    "lang-da", "DANISH", "Tiếng Đan Mạch",
    "Danish interface language", "Gói ngôn ngữ giao diện tiếng Đan Mạch",
    StoreCategory::Languages, "/languages", "da.cplang", 338798, "330.9 KB", true, true
  },
  {
    "lang-nl", "DUTCH", "Tiếng Hà Lan",
    "Dutch interface language", "Gói ngôn ngữ giao diện tiếng Hà Lan",
    StoreCategory::Languages, "/languages", "nl.cplang", 358841, "350.4 KB", true, true
  },
  {
    "lang-fi", "FINNISH", "Tiếng Phần Lan",
    "Finnish interface language", "Gói ngôn ngữ giao diện tiếng Phần Lan",
    StoreCategory::Languages, "/languages", "fi.cplang", 348537, "340.4 KB", true, true
  },
  {
    "lang-fr", "FRENCH", "Tiếng Pháp",
    "French interface language", "Gói ngôn ngữ giao diện tiếng Pháp",
    StoreCategory::Languages, "/languages", "fr.cplang", 378161, "369.3 KB", true, true
  },
  {
    "lang-de", "GERMAN", "Tiếng Đức",
    "German interface language", "Gói ngôn ngữ giao diện tiếng Đức",
    StoreCategory::Languages, "/languages", "de.cplang", 386329, "377.3 KB", true, true
  },
  {
    "lang-he", "HEBREW", "Tiếng Do Thái",
    "Hebrew interface language", "Gói ngôn ngữ giao diện tiếng Do Thái",
    StoreCategory::Languages, "/languages", "he.cplang", 420532, "410.7 KB", true, true
  },
  {
    "lang-hu", "HUNGARIAN", "Tiếng Hungary",
    "Hungarian interface language", "Gói ngôn ngữ giao diện tiếng Hungary",
    StoreCategory::Languages, "/languages", "hu.cplang", 377566, "368.7 KB", true, true
  },
  {
    "lang-id", "INDONESIAN", "Tiếng Indonesia",
    "Indonesian interface language", "Gói ngôn ngữ giao diện tiếng Indonesia",
    StoreCategory::Languages, "/languages", "id.cplang", 356479, "348.1 KB", true, true
  },
  {
    "lang-it", "ITALIAN", "Tiếng Ý",
    "Italian interface language", "Gói ngôn ngữ giao diện tiếng Ý",
    StoreCategory::Languages, "/languages", "it.cplang", 365963, "357.4 KB", true, true
  },
  {
    "lang-ja", "JAPANESE", "Tiếng Nhật",
    "Japanese interface language", "Gói ngôn ngữ giao diện tiếng Nhật",
    StoreCategory::Languages, "/languages", "ja.cplang", 427987, "418.0 KB", true, true
  },
  {
    "lang-kk", "KAZAKH", "Tiếng Kazakh",
    "Kazakh interface language", "Gói ngôn ngữ giao diện tiếng Kazakh",
    StoreCategory::Languages, "/languages", "kk.cplang", 542499, "529.8 KB", true, true
  },
  {
    "lang-lt", "LITHUANIAN", "Tiếng Litva",
    "Lithuanian interface language", "Gói ngôn ngữ giao diện tiếng Litva",
    StoreCategory::Languages, "/languages", "lt.cplang", 363284, "354.8 KB", true, true
  },
  {
    "lang-nb", "NORWEGIAN", "Tiếng Na Uy",
    "Norwegian interface language", "Gói ngôn ngữ giao diện tiếng Na Uy",
    StoreCategory::Languages, "/languages", "nb.cplang", 336599, "328.7 KB", true, true
  },
  {
    "lang-ook", "ORANGUTAN", "Tiếng Đười ươi (Ook)",
    "Ook interface language", "Gói ngôn ngữ giao diện tiếng Đười ươi",
    StoreCategory::Languages, "/languages", "ook.cplang", 9115, "8.9 KB", true, true
  },
  {
    "lang-fa", "PERSIAN", "Tiếng Ba Tư",
    "Persian interface language", "Gói ngôn ngữ giao diện tiếng Ba Tư",
    StoreCategory::Languages, "/languages", "fa.cplang", 492087, "480.6 KB", true, true
  },
  {
    "lang-pl", "POLISH", "Tiếng Ba Lan",
    "Polish interface language", "Gói ngôn ngữ giao diện tiếng Ba Lan",
    StoreCategory::Languages, "/languages", "pl.cplang", 357826, "349.4 KB", true, true
  },
  {
    "lang-pt-br", "PORTUGUESE (BRAZIL)", "Tiếng Bồ Đào Nha (Brazil)",
    "Brazilian Portuguese interface language", "Gói ngôn ngữ tiếng Bồ Đào Nha (Brazil)",
    StoreCategory::Languages, "/languages", "pt-BR.cplang", 357362, "349.0 KB", true, true
  },
  {
    "lang-pt-pt", "PORTUGUESE (PORTUGAL)", "Tiếng Bồ Đào Nha (Bồ Đào Nha)",
    "European Portuguese interface language", "Gói ngôn ngữ tiếng Bồ Đào Nha (Bồ Đào Nha)",
    StoreCategory::Languages, "/languages", "pt-PT.cplang", 358015, "349.6 KB", true, true
  },
  {
    "lang-ro", "ROMANIAN", "Tiếng Romania",
    "Romanian interface language", "Gói ngôn ngữ giao diện tiếng Romania",
    StoreCategory::Languages, "/languages", "ro.cplang", 367389, "358.8 KB", true, true
  },
  {
    "lang-ru", "RUSSIAN", "Tiếng Nga",
    "Russian interface language", "Gói ngôn ngữ giao diện tiếng Nga",
    StoreCategory::Languages, "/languages", "ru.cplang", 534704, "522.2 KB", true, true
  },
  {
    "lang-sk", "SLOVAK", "Tiếng Slovakia",
    "Slovak interface language", "Gói ngôn ngữ giao diện tiếng Slovakia",
    StoreCategory::Languages, "/languages", "sk.cplang", 355767, "347.4 KB", true, true
  },
  {
    "lang-sl", "SLOVENIAN", "Tiếng Slovenia",
    "Slovenian interface language", "Gói ngôn ngữ giao diện tiếng Slovenia",
    StoreCategory::Languages, "/languages", "sl.cplang", 336965, "329.1 KB", true, true
  },
  {
    "lang-es", "SPANISH", "Tiếng Tây Ban Nha",
    "Spanish interface language", "Gói ngôn ngữ giao diện tiếng Tây Ban Nha",
    StoreCategory::Languages, "/languages", "es.cplang", 372364, "363.6 KB", true, true
  },
  {
    "lang-sv", "SWEDISH", "Tiếng Thụy Điển",
    "Swedish interface language", "Gói ngôn ngữ giao diện tiếng Thụy Điển",
    StoreCategory::Languages, "/languages", "sv.cplang", 346171, "338.1 KB", true, true
  },
  {
    "lang-th", "THAI", "Tiếng Thái",
    "Thai interface language", "Gói ngôn ngữ giao diện tiếng Thái",
    StoreCategory::Languages, "/languages", "th.cplang", 683025, "667.0 KB", true, true
  },
  {
    "lang-tr", "TURKISH", "Tiếng Thổ Nhĩ Kỳ",
    "Turkish interface language", "Gói ngôn ngữ giao diện tiếng Thổ Nhĩ Kỳ",
    StoreCategory::Languages, "/languages", "tr.cplang", 364836, "356.3 KB", true, true
  },
  {
    "lang-uk", "UKRAINIAN", "Tiếng Ukraina",
    "Ukrainian interface language", "Gói ngôn ngữ giao diện tiếng Ukraina",
    StoreCategory::Languages, "/languages", "uk.cplang", 523193, "510.9 KB", true, true
  },
  {
    "lang-ca-valencia", "VALENCIAN", "Tiếng Valencia",
    "Valencian interface language", "Gói ngôn ngữ giao diện tiếng Valencia",
    StoreCategory::Languages, "/languages", "ca-valencia.cplang", 360534, "352.1 KB", true, true
  },
  // Resource packs (ResourcePacks.generated.h). Sizes are the whole pack.
  {
    "res-pet", "PET RESOURCES", "Tài nguyên Thú cưng",
    "Artwork the PET app needs", "Hình ảnh cần cho app Thú cưng (PET)",
    StoreCategory::Resources, "/apps/pet-v2", "", 10903670, "10.4 MB", false, false, &kResourcePacks[0]
  },
  {
    "res-quest", "READING QUEST RESOURCES", "Tài nguyên Reading Quest",
    "Artwork Reading Quest needs", "Hình ảnh cần cho Reading Quest",
    StoreCategory::Resources, "/apps/reading-adventure-v2", "", 28724452, "27.4 MB", false, false, &kResourcePacks[1]
  },
  {
    "res-intercept", "THE INTERCEPT RESOURCES", "Tài nguyên The Intercept",
    "Artwork The Intercept needs", "Hình ảnh cần cho The Intercept",
    StoreCategory::Resources, "/apps/intercept", "", 276357, "269.9 KB", false, false, &kResourcePacks[2]
  },
};

inline constexpr size_t kStoreItemCount = sizeof(kStoreItems) / sizeof(kStoreItems[0]);
