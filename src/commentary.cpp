#include "commentary.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>

namespace cs {

namespace {

int piece_cp_val(PieceType pt) {
    switch (pt) {
        case PAWN: return 100;
        case KNIGHT: return 300;
        case BISHOP: return 320;
        case ROOK: return 500;
        case QUEEN: return 900;
        case KING: return 10000;
        default: return 0;
    }
}

std::string piece_label_cap(PieceType pt) {
    switch (pt) {
        case PAWN: return "Pawn";
        case KNIGHT: return "Knight";
        case BISHOP: return "Bishop";
        case ROOK: return "Rook";
        case QUEEN: return "Queen";
        case KING: return "King";
        default: return "piece";
    }
}

std::string piece_label_low(PieceType pt) {
    switch (pt) {
        case PAWN: return "pawn";
        case KNIGHT: return "knight";
        case BISHOP: return "bishop";
        case ROOK: return "rook";
        case QUEEN: return "queen";
        case KING: return "king";
        default: return "piece";
    }
}

struct QuipVars {
    std::string san;
    std::string best;
    std::string piece;
    std::string cap;
    std::string hung;
    std::string sq;
    std::string motif;
    std::string eval;
};

std::string fill_template(std::string_view tpl, const QuipVars& v) {
    std::string out;
    out.reserve(tpl.size() + 24);
    for (size_t i = 0; i < tpl.size(); ++i) {
        if (tpl[i] == '{') {
            auto end = tpl.find('}', i + 1);
            if (end != std::string_view::npos) {
                std::string_view key = tpl.substr(i + 1, end - i - 1);
                if (key == "san") out += v.san;
                else if (key == "best") out += (v.best.empty() ? v.san : v.best);
                else if (key == "piece") out += (v.piece.empty() ? "piece" : v.piece);
                else if (key == "cap") out += (v.cap.empty() ? "piece" : v.cap);
                else if (key == "hung") out += (v.hung.empty() ? (v.piece.empty() ? "piece" : v.piece) : v.hung);
                else if (key == "sq") out += v.sq;
                else if (key == "motif") out += (v.motif.empty() ? "tactic" : v.motif);
                else if (key == "eval") out += v.eval;
                i = end;
                continue;
            }
        }
        out.push_back(tpl[i]);
    }
    return out;
}

template <size_t N>
std::string pick_quip(const std::array<const char*, N>& pool, uint64_t seed, const QuipVars& vars) {
    uint64_t h = seed ^ (seed >> 33);
    h *= 0xff51afd7ed558ccdULL;
    h ^= h >> 33;
    return fill_template(pool[h % N], vars);
}

// --- Categorized Joke Banks (Coach + Roast) ---

constexpr std::array<const char*, 12> CHECKMATE_COACH = {
    "Lights out! {san} delivers a picture-perfect checkmate.",
    "Checkmate with {san}! Not a single escape square left on the board.",
    "Clean finish! {san} closes the curtain in style.",
    "That's game! {san} puts the enemy king in permanent retirement.",
    "Surgical precision—{san} wraps it up neatly.",
    "No mercy, no counterplay: {san} seals the victory.",
    "And boom goes the king. {san} is checkmate!",
    "Textbooks are taking notes on {san}. GG!",
    "One final knock on the door with {san}—and nobody's answering.",
    "Zero legal moves remain. {san} takes the whole point home.",
    "Flawless execution! {san} delivers the knockout.",
    "Checkmate! Time to hit Rematch and act like you planned it all along."
};

constexpr std::array<const char*, 12> CHECKMATE_ROAST = {
    "{san} is checkmate. Somebody call an ambulance—but not for you.",
    "Game over with {san}. Your opponent's king just filed for unemployment.",
    "{san}#!! Pack up the pieces, turn off the monitor, goodnight.",
    "Checkmate! Honestly I half expected a mouse slip, nicely done.",
    "{san} ends their whole career. Zero survival instinct detected on the other side.",
    "GG with {san}. Even Stockfish paused to clap slowly.",
    "King trapped in 4K Ultra HD. {san} drops the mic.",
    "{san}# — their pieces are still waiting in line to develop.",
    "You actually found checkmate instead of shuffling for 40 moves. Proud of you.",
    "{san} delivers mate! Somewhere a chess coach just shed a single tear.",
    "Clean kill with {san}. No stalemate tragedies today!",
    "Total demolition: {san} sends the opponent straight to the lobby."
};

constexpr std::array<const char*, 12> BRILLIANT_COACH = {
    "WHAT A SHOT! {san} sacrifices material to blow the position wide open!",
    "Brilliant!! {san} proves tactics beat counting pawns every day of the week.",
    "Pure artistry with {san}! Leaving that {piece} en prise takes nerves of steel.",
    "Double exclamation mark earned! {san} turns the board into fireworks.",
    "Grandmaster vision! Most players never even consider {san}.",
    "Fearless chess! Sacrificing with {san} pays off big time.",
    "Tal would be proud—{san} throws caution out the window and wins.",
    "Dynamic masterpiece! {san} rips open lines straight at the enemy king.",
    "Oh, that is spicy! {san} offers the {piece} and dares them to take it.",
    "Incredible intuition: {san} is worth a spot in your highlight reel.",
    "Bold, creative, and 100% sound—bravo on {san}!",
    "That {piece} on {sq} is a Trojan horse. Brilliant {san}!"
};

constexpr std::array<const char*, 12> BRILLIANT_ROAST = {
    "Wait... {san} wasn't a mouse slip?! You're telling me you MEANT that?! Genius!",
    "Okay Mikhail Tal, calm down—{san} actually works!!",
    "Hold on, let me double check... yes, leaving the {piece} on {sq} is literally Brilliant!!",
    "99% of players hang a piece and cry; you play {san} and get two cyan exclamation marks.",
    "Did an engine possess your mouse for a second? {san} is filthy.",
    "Your opponent thought you blundered with {san}. Narrator: they did not know.",
    "{san}!! Throwing pieces at the king until geometry breaks—legendary.",
    "Either you're a secret GM or you clicked the wrong square and got insanely lucky. Respect.",
    "That {piece} sacrifice with {san} just ruined their whole evening.",
    "Pure disrespect on {sq}! {san} deserves a slow-motion replay.",
    "I apologize for doubting you. {san} is certified galaxy-brain chess.",
    "You just sacrificed the {piece} like rent wasn't due. Unbelievable!"
};

constexpr std::array<const char*, 10> GREAT_COACH = {
    "Great find! {san} was the ONLY move holding everything together.",
    "Clutch decision! Anything else slipped, and you nailed {san}.",
    "Ice in the veins—{san} threads the single winning needle.",
    "Tough position, sharp calculation! {san} is the only move that works.",
    "Pinpoint accuracy under pressure with {san}!",
    "Only one narrow bridge crossed that canyon, and you walked right over it: {san}.",
    "Critical moment handled like a pro! {san} keeps full control.",
    "When only one move saves the day, {san} steps up.",
    "Single-exclamation precision: {san} refuses to let the edge slip.",
    "Sharp! Any alternative lost the thread, making {san} a great move."
};

constexpr std::array<const char*, 10> GREAT_ROAST = {
    "Literally 1 good move out of 35 legal ones and you actually clicked {san}. Respect.",
    "High-wire act with zero safety net—and {san} somehow stayed on the rope.",
    "Do you know how many other moves lost on the spot? All of them except {san}.",
    "Okay, who fed you {san}?! Clutch beyond belief.",
    "You walked past 20 cliffs and stepped right on the only solid brick: {san}.",
    "{san}! One single pixel off and it was disaster—clean survival.",
    "No room for guesswork there, and {san} nailed the tightrope.",
    "Everyone else tilts and loses here; you drop {san} like it's Tuesday.",
    "Only-move radar actually turned on for {san}!",
    "Plot armor activated: {san} saves the entire game."
};

constexpr std::array<const char*, 12> MISSED_MATE_COACH = {
    "Ouch! Checkmate was right there on the board with {best}!",
    "So close! Playing {san} lets the opponent survive—{best} forced mate.",
    "Hold the celebration! {best} ended the game on the spot.",
    "You let them off the hook! Before moving, check if {best} traps the king.",
    "Forced checkmate slipped away after {san}. Peek closely at {best}!",
    "Heartbreaker—{best} would have wrapped up a guaranteed win right now.",
    "Always look for checks first! {best} turned out to be unstoppable.",
    "The king was boxed in! Next time spot {best} before touching another piece.",
    "Missed knockout punch: {best} led directly to checkmate.",
    "Mercy rule in effect? {best} was checkmate instead of {san}.",
    "That winning net had a giant sign pointing to {best}.",
    "Golden opportunity missed—the engine spots forced mate starting with {best}."
};

constexpr std::array<const char*, 12> MISSED_MATE_ROAST = {
    "BRO. {best} WAS CHECKMATE. You literally let them walk out of jail!",
    "The enemy king was handcuffed in the backseat and {san} opened the door.",
    "Why win in 1 move with {best} when you can suffer for 30 more moves with {san}?",
    "Checkmate was waving neon glowsticks yelling '{best}!' and you walked straight past it.",
    "Are you getting paid by the move? {best} ended the match!",
    "Stockfish just put its head through the monitor after seeing {san} over {best}.",
    "Generous king-rescue service! {best} was lethal.",
    "Your pieces set up the whole party and {san} forgot to blow out the candles ({best}).",
    "If chess had a 'refuse to win' award, {san} just took gold ahead of {best}.",
    "The opponent is currently sweating thanking the chess gods you missed {best}.",
    "Wait—did you want to play longer because you paid for the whole board? {best} wins!",
    "Certified heartbreak moment: {best} was literally forcing mate."
};

constexpr std::array<const char*, 12> ALLOWS_MATE_COACH = {
    "Watch out! {san} walks straight into checkmate.",
    "Danger on the king's side—{san} leaves the back door wide open.",
    "Checkmate threat missed! Opponent now has a knockout reply after {san}.",
    "Oops! {san} abandons the king's crucial defenders—{best} kept things safe.",
    "Alarm bells ringing! Always scan opponent checks before playing {san}.",
    "One slip and the king is surrounded—{best} defended that mate threat.",
    "Fatal oversight on defense: {san} lets their attack land cleanly.",
    "Before rushing {san}, check what their Queen and Rook can hit next move.",
    "Everything else could wait—stopping mate required {best}.",
    "The king just lost its bodyguards after {san}.",
    "Oof, {san} hands over a forced mate. Tough break!",
    "Tactical blindspot—{best} kept the king guarded against the mating net."
};

constexpr std::array<const char*, 12> ALLOWS_MATE_ROAST = {
    "Congratulations, you just invited the opponent straight into your king's living room. Checkmate!",
    "Who needs king safety anyway, right? {san} rolls out the red carpet to Mate Street.",
    "King: 'Protect me!' You playing {san}: 'Best I can do is good luck.'",
    "Blink twice if you thought your king could fly off the board after {san}.",
    "{san} is basically typing '/ff' with extra steps.",
    "Opponent couldn't believe their eyes either—mate incoming after {san}.",
    "You left the front door, back door, and roof open with {san}. Needed {best}!",
    "Checkmate alert! The defense clocked out early on {san}.",
    "Bold defense strategy: simply ignore the opponent's mate threat and play {san}.",
    "Plot twist nobody wanted: {san} delivers your own king directly to the guillotine.",
    "Defense.exe stopped responding after {san}. {best} was right there!",
    "Did you forget your king isn't allowed to respawn after {san}?"
};

constexpr std::array<const char*, 12> HUNG_QUEEN_COACH = {
    "Oh no, my Queen!! {san} leaves the Queen unprotected!",
    "Costly mouse slip? Your Queen is hanging after {san}—{best} kept her safe.",
    "Always do a quick Queen-safety check before releasing the mouse on {san}!",
    "That hurts—the Queen just walked into free fire with {san}.",
    "9 points just vanished! {best} saved the Queen and kept you in the game.",
    "Never let your strongest piece sit undefended like after {san}.",
    "Big oops! Opponent can scoop up a free Queen right now.",
    "The Queen got stranded far from support after {san}.",
    "One-second blunder check could save that Queen next time! Try {best}.",
    "Oof, losing the Queen cleanly on {sq} swings the whole evaluation.",
    "Careful! You just donated your Queen when {best} was solid.",
    "Even greats hang their Queen in fast games—shake it off and spot {best}!"
};

constexpr std::array<const char*, 12> HUNG_QUEEN_ROAST = {
    "THE BOTEZ GAMBIT! An iconic sacrifice of the Queen for literally zero compensation.",
    "Did your Queen have a restraining order against staying on the board? What is {san}?!",
    "Nine points. Gone. Poof. Magic trick of the century after {san}.",
    "Andrea Botez would shed a tear of pride watching {san} drop that Queen.",
    "Your Queen just walked onto {sq} wearing a giant 'FREE SNACK' sign.",
    "Okay hear me out: maybe you play better WITHOUT a Queen? Let's find out after {san}.",
    "9 points donated directly to charity. Your opponent says thank you very much.",
    "Was {san} a tribute to the chess gods? Because that Queen isn't coming back.",
    "Queen safety status after {san}: 404 Not Found.",
    "I'm sure losing the Queen was all part of a deep 14-move psychological ploy. Right? Needed {best}.",
    "Speedrun any% losing a Queen: {san} sets a new personal record.",
    "You moved the Queen to {sq} like enemy pieces aren't allowed to move diagonally."
};

constexpr std::array<const char*, 12> HUNG_PIECE_COACH = {
    "Careful! {san} drops a {hung} for free.",
    "Watch out—your {hung} is hanging after {san}. {best} kept material equal.",
    "A classic CCT check (Checks, Captures, Threats) catches that {hung} tactic before playing {san}.",
    "Free {hung} alert! Moving {san} left a defender short.",
    "Ouch! Leaving the {hung} unprotected after {san} tilts the balance.",
    "One loose defender cost a {hung} here—next time look at {best}.",
    "Undefended pieces are tactical magnets! {san} leaves the {hung} exposed.",
    "Close call turned blunder—that {hung} can be captured right away after {san}.",
    "Always recount attackers vs defenders before clicking {san}!",
    "Tough break—dropping a {hung} puts real pressure on your defense. ({best})",
    "Your opponent has a clean tactic to win a {hung} after {san}.",
    "Remember: loose pieces drop off! Guard that {hung} instead of {san}."
};

constexpr std::array<const char*, 12> HUNG_PIECE_ROAST = {
    "Hello? Calling Lost & Found—someone left a free {hung} sitting on the board after {san}.",
    "Giving away a whole {hung} for vibes? Bold economic policy.",
    "Your {hung} just stood up, packed its bags, and joined the enemy team after {san}.",
    "Enemy pieces saw that {hung} after {san} like sharks smelling blood.",
    "You counted defenders... right? Wait, nobody counted defenders before {san}.",
    "Free {hung} giveaway! No entry fee, just click {san}.",
    "That {hung} didn't even get a proper goodbye—just abandoned on the spot after {san}.",
    "Why trade fairly when you can gift a {hung} and test your endgame grit? ({best})",
    "Did you forget that enemy piece on the edge of the board exists? RIP {hung}.",
    "Zero compensation, 100% generosity. That {hung} is gone after {san}.",
    "Loose piece? No, that's an express delivery {hung} with same-day shipping.",
    "Even the pawns are looking away in embarrassment after {san} hung the {hung}."
};

constexpr std::array<const char*, 10> THROW_COACH = {
    "Huge swing! You had a winning grip here—{best} kept everything locked down.",
    "Ah, winning positions are the hardest to finish! {san} lets them back in.",
    "Slow down when you're winning big! {best} preserved your huge advantage.",
    "From smooth sailing to stormy waters: {san} gives away most of the lead.",
    "Always ask what your opponent's one trick is before playing {san}!",
    "The eval bar just took a bungee jump after {san}. Better was {best}.",
    "Deep breath! When up big, focus on trading down or playing safe like {best}.",
    "One impatient step with {san} turns a clean win into a dogfight.",
    "You did all the hard work to get ahead, then tripped right before the finish line on {san}.",
    "Tough momentum shift—{best} kept full control instead of {san}."
};

constexpr std::array<const char*, 10> THROW_ROAST = {
    "THE EVAL BAR JUST JUMPED OUT A 10TH-FLOOR WINDOW!!",
    "You had a 99% winning grip and decided 'nah, let's make this thrilling' with {san}.",
    "Snatching chaos from the jaws of a completely clean victory—classic {san}.",
    "The engine went from sipping iced coffee to hyperventilating in 0.2 seconds after {san}.",
    "All you had to do was NOT play {san}. Literally anything solid like {best} won easily!",
    "That graph went vertical in the wrong direction faster than crypto in 2022.",
    "Throwing a +5 position like it's a hot potato—{san} makes chess chaotic again.",
    "Opponent was drafting their resignation speech and then you played {san}.",
    "Plot twist nobody ordered: {san} resurrects a completely dead opponent.",
    "Congratulations, you turned an easy Sunday stroll into a thriller movie ({best})."
};

constexpr std::array<const char*, 14> BLUNDER_COACH = {
    "Blunder! {san} hands over a major tactical chance—{best} was much stronger.",
    "Whoa, slow down! {san} lets the advantage slip away fast. Look at {best}.",
    "Tough miss on {san}—try pausing 5 seconds on critical turns to spot {best}.",
    "Tactical alert: after {san}, the opponent gets strong counterplay instead of {best}.",
    "Oof, {san} misses the key idea of the position ({best}).",
    "That hurts the eval bar! {best} kept things cohesive while {san} creates weaknesses.",
    "Don't beat yourself up—spotting why {best} works makes you stronger next game.",
    "Big turning point: {san} goes the wrong direction when {best} held the fort.",
    "Check every forcing reply before clicking {san}! Opponent wins tempo right away.",
    "Rough moment after {san}, though tactical puzzles help spot traps like {best} faster.",
    "Your position suddenly cracked open after {san}. Needed {best} here.",
    "Ouch—{san} overlooks a nasty tactical shot. Review {best}!",
    "One sleepy move ({san}) can undo ten sharp ones. Stay alert!",
    "Lesson position right here: {best} solved the problem cleanly, whereas {san} struggled."
};

constexpr std::array<const char*, 14> BLUNDER_ROAST = {
    "Certified ?? moment. Did your cat walk across the trackpad on {san}?",
    "Let's pretend {san} never happened and look immediately at {best}. Please.",
    "That move didn't just lose a pawn, it lowered my chess Elo just looking at it.",
    "Two question marks: one for clicking {san}, one for not double checking.",
    "Your pieces actually tried to hold hands and stop you from playing {san}.",
    "Okay no judgment... actually slight judgment. Why {san} when {best} was glowing?!",
    "Even the 1100 bot flinched when {san} hit the board.",
    "Chess speaks for itself—and right now it's screaming '{best}!' after {san}.",
    "I think you invented a brand-new way to give up advantage with {san}.",
    "Bold new opening theory: throw everything out the window with {san}.",
    "Spoiler alert: {san} is going straight into today's Mistakes Trainer deck.",
    "Stockfish took half a millisecond to decide {san} hurts its feelings.",
    "Was {san} a premove gone horribly rogue? Because ouch.",
    "At least it makes the evaluation graph look like a rollercoaster!"
};

constexpr std::array<const char*, 12> MISTAKE_COACH = {
    "Mistake—{san} gives away momentum. {best} kept the pressure on.",
    "Not ideal! {san} lets the opponent equalize comfortably; {best} was sharper.",
    "Small slip with {san} misses a cleaner path starting with {best}.",
    "Good instinct looking active, though {san} overextends—{best} stayed solid.",
    "Close idea, wrong timing! {best} hit much harder than {san}.",
    "This lets them breathe a little after {san}. Keep your eye on {best}!",
    "A bit too loose with {san}; tightening up with {best} preserved your edge.",
    "Opponent gets an easier game after {san} than after {best}.",
    "Tricky spot! {best} kept all your pieces coordinated unlike {san}.",
    "Not disastrous, just inaccurate enough that {best} clearly outscores {san}.",
    "Missed a cleaner tactical follow-up by playing {san} instead of {best}.",
    "Solid try, slightly rushed—taking a beat finds {best}."
};

constexpr std::array<const char*, 12> MISTAKE_ROAST = {
    "Not quite full disaster, just medium-rare regret: {san} instead of {best}.",
    "Single question mark! Like putting cereal before the bowl—questionable, survivable.",
    "Not a catastrophe, just gently handing them a coupon for a better position.",
    "Did you flip a coin between {san} and {best}? Because it landed sideways.",
    "Slightly suspicious choice on {san}. Your opponent doesn't hate it.",
    "{san}? Look, I've seen worse, mostly in 1+0 time scrambles at 3 AM.",
    "Just one casual mistake to keep the audience entertained—needed {best}.",
    "Your pieces asked for {best} and got {san} from wish.com.",
    "Oopsie-daisy! {san} leaves the door slightly cracked open for them.",
    "You had {best} right there and chose chaos-lite with {san}.",
    "It's not a blunder yet, it's a pre-blunder warm-up.",
    "Solid move... if you were trying to help Black/White feel comfortable."
};

constexpr std::array<const char*, 10> INACC_COACH = {
    "Slight inaccuracy ({san})—still very playable, though {best} was crisper.",
    "Minor edge lost with {san}; {best} kept slightly stronger piece activity.",
    "Reasonable human move ({san}), just a touch slow compared to {best}.",
    "No panic! {san} only drops a fraction—{best} pushed harder.",
    "Tiny slip on {san}, easily fixable in practical play. Compare with {best}.",
    "Humanly understandable {san}, while computer precision favors {best}.",
    "Keeps the game balanced, though {best} posed trickier questions.",
    "A bit passive with {san}; {best} grabbed space instead.",
    "Nothing fatal here—{san} just relaxes the pressure a bit early.",
    "Fine practical choice, only slightly less accurate than {best}."
};

constexpr std::array<const char*, 10> INACC_ROAST = {
    "Tiny ?! wobble on {san}. Not tragic, just slightly picky engine disapproval.",
    "{best} was A-grade, {san} gets a B-minus for effort.",
    "Calm down, it's only an inaccuracy—basically jaywalking in chess.",
    "Stockfish squinted at {san} and went 'eh, I guess if you insist.'",
    "Not bad enough to cry about, just annoying enough for ?! to haunt your PGN.",
    "Your engine mentor sighed quietly at {san} while pointing toward {best}.",
    "Micro-mistake! Almost good enough to fool humans.",
    "Could be worse—at least {san} didn't set the board on fire.",
    "Slight lukewarm potato of a move compared to {best}.",
    "A polite tap on the wrist for {san}; {best} kept the heat on."
};

constexpr std::array<const char*, 12> TACTIC_GOOD_COACH = {
    "Sharp tactics! {san} lands a {motif} cleanly.",
    "Great pattern recognition—{san} hits with a textbook {motif}!",
    "Boom! That {motif} with {san} puts serious pressure on the board.",
    "Classic tactical motif executed! {san} creates multiple headaches at once.",
    "Eyes on the tactics! {san} forces uncomfortable concessions right away.",
    "Clean geometry on {san}—nothing escapes that {motif}!",
    "Tactics win games, and {san} proves why with a clean {motif}.",
    "Love seeing moves like {san}—spot a {motif}, play it immediately!",
    "That {motif} turns piece coordination into concrete material gains.",
    "Precision tactical strike: {san} hits two problems at once.",
    "Textbooks show diagrams like {san} in Chapter 1: {motif}!",
    "Relentless tactical pressure with {san}!"
};

constexpr std::array<const char*, 12> TACTIC_GOOD_ROAST = {
    "SNIPED!! {san} slaps a {motif} right on their forehead.",
    "They walked straight into that {motif} with zero peripheral vision. Clean {san}!",
    "Call a locksmith—their pieces are completely frozen after that {motif}!",
    "Look how smooth {san} looks! Textbook geometry bullying.",
    "Ooh, {motif} alert!! Time for your opponent to stare at the ceiling.",
    "Did they skip the puzzles playlist? Because {san} just cooked them with a {motif}.",
    "Disgustingly clean {san}. Their King/Queen never stood a chance.",
    "Tactical sniper mode enabled: {san} nails the {motif}!",
    "I know they didn't see {san} coming until the animation finished.",
    "Two birds, one {piece}, zero mercy: {san}!",
    "Their position just folded like a lawn chair against {san}.",
    "Certified highlight clip right there—{motif} on demand!"
};

constexpr std::array<const char*, 8> PROMO_COACH = {
    "Welcome to the board, new {piece}! {san} pays off the passed pawn push.",
    "Passed pawn mission accomplished—{san} promotes with huge power!",
    "Promotion with {san}! Endgames are all about getting pawns across.",
    "Straight to the eighth rank! {san} shifts the balance massively.",
    "Nothing stops a rolling passer—{san} cashes in big!",
    "Hard work pays off: that pawn just graduated to a {piece} with {san}!",
    "Clean conversion! {san} transforms a humble pawn into maximum firepower.",
    "Endgame perfection—{san} promotes right on schedule."
};

constexpr std::array<const char*, 8> PROMO_ROAST = {
    "Promotion!! From minimum-wage pawn to heavyweight champion with {san}.",
    "New boss just spawned on {sq}!! Nobody stopped that pawn.",
    "Look at that pawn casually waltzing into the endzone: {san}!",
    "Upgraded at checkout! {san} drops a shiny new {piece} on the board.",
    "Pawn promotion achieved—now don't accidentally stalemate them!",
    "Rent paid in full: pawn cashes in for a fresh {piece} on {sq}.",
    "They ignored that pawn for five moves and now it's a {piece} ({san}). Surprise!",
    "Zero brakes on that file—touchdown {san}!"
};

constexpr std::array<const char*, 8> CASTLE_COACH = {
    "King tucked safely away! Castling early connects the rooks cleanly.",
    "Smart fundamentals with {san}—king safety and rook activation in one move.",
    "Textbooks love early castling like {san}. Central pins vanish instantly!",
    "King out of danger, rook ready to join the center—solid {san}.",
    "Good discipline! Getting {san} played keeps back-rank worries low.",
    "Safe and sound! {san} brings the king into a cozy fortress.",
    "Prioritizing king safety with {san} keeps tactical accidents away.",
    "Nice—king sheltered, rook mobilized with {san}."
};

constexpr std::array<const char*, 8> CASTLE_ROAST = {
    "Castling! Look at you being a responsible adult and moving the king to safety.",
    "{san}: king clocks out into a gated community while the peasants fight downtown.",
    "Sensible {san}! King said 'I don't trust the e-file anymore, peace.'",
    "Actually castling instead of leaving the king naked in the center—growth!",
    "King went into witness protection behind those pawns with {san}.",
    "Smart bunker upgrade ({san}). Attackers hate this one simple trick.",
    "Safety first, chaos second. Solid {san}!",
    "King took one look at the center and hopped onto the escape shuttle ({san})."
};

constexpr std::array<const char*, 10> BOOK_COACH = {
    "Straight out of grandmaster opening theory ({san}).",
    "Clean book move! Keeping development sharp and sound.",
    "Textbook opening play with {san}—right on main theory.",
    "Sound preparation! {san} follows well-tested opening principles.",
    "Strong theory knowledge: {san} controls key central squares early.",
    "Smooth sailing through opening book lines with {san}.",
    "Classical theory approved—{san} keeps everything harmonic.",
    "Right on script! Ready for whatever middlegame comes next.",
    "Booked up! {san} saves clock and avoids early opening traps.",
    "Nothing rusty here—{san} hits a top book choice."
};

constexpr std::array<const char*, 10> BOOK_ROAST = {
    "Still in opening theory ({san})—either you studied or you guessed really well.",
    "Look at Professor {san} flexing that YouTube opening course.",
    "Theory status: completely unbothered. Even the computer nods.",
    "Zero original thoughts needed yet—{san} runs straight down the textbook highway.",
    "Certified book move. Enjoy it while it lasts before chaos hits on move 9!",
    "Wait, someone actually remembers theory past move 4? Respect.",
    "Stockfish approves {san} as certified opening muscle memory.",
    "Pure autopilot theory ({san}). Clock barely ticked!",
    "Opening course paying rent right now with {san}.",
    "Clean book prep! Let's see what happens the second theory runs out."
};

constexpr std::array<const char*, 8> EARLY_OUT_OF_BOOK_COACH = {
    "Whoa, leaving theory already on {san}! True street chess begins now.",
    "Original territory! Playing {san} takes the game straight out of the textbook.",
    "No more book map—both players are navigating on pure instinct from {san}!",
    "Creative sidestep with {san}! Keeping opponents out of their comfort zone early.",
    "The opening book closes right here after {san}. Time to think on your own!",
    "Independent chess starts at move {sq}? Bold choice with {san}.",
    "Throwing out the opening notes early with {san}—keep fundamentals sharp!",
    "Wild terrain ahead! Everything after {san} is brand new territory."
};

constexpr std::array<const char*, 8> EARLY_OUT_OF_BOOK_ROAST = {
    "Move 5 and the opening book ALREADY caught fire?! True freestyle chess begins!",
    "Theory? Never heard of her. {san} just drove straight off the highway.",
    "Congrats, 200 years of grandmaster opening study just gave up on you at {san}.",
    "Out of book already! Both players officially winging it from here on out.",
    "You really looked at {san} and said 'I don't read manuals.'",
    "Opening theory left the chat after {san}. Pure vibes from this move forward.",
    "Wait—out of theory THIS fast?! Did someone invent a new sideline at midnight?",
    "Book expired immediately. Good luck to both engines and both humans!"
};

constexpr std::array<const char*, 12> BEST_COACH = {
    "Top engine choice! {san} finds the strongest move on the board.",
    "Spot on! {san} maximizes piece activity and keeps full control.",
    "Crisp play—{san} is the exact number-one recommendation.",
    "Engine-approved! {san} hits the cleanest continuation.",
    "Awesome vision—finding {san} shows strong positional intuition.",
    "Gold-star accuracy with {san}!",
    "Right on the money! {san} doesn't waste a single tempo.",
    "Super clean move—every piece improves with {san}.",
    "Master-level precision on {san}!",
    "Zero complaints from the silicon brain: {san} is #1.",
    "Strong, confident, and accurate—{san} keeps everything humming.",
    "Great balance of safety and initiative with {san}!"
};

constexpr std::array<const char*, 12> BEST_ROAST = {
    "Chefs kiss! {san} is literally the engine's #1 favorite move.",
    "Look at that green star on {san}—someone locked in today.",
    "Top-shelf accuracy! Stockfish couldn't suggest anything better than {san}.",
    "Clean!! Even my roast instincts have nothing bad to say about {san}.",
    "Certified {san} connoisseur—zero wasted moves.",
    "Clinical stuff! {san} makes chess look suspiciously easy.",
    "Wait, did you turn on grandmaster mode for {san}? Dead accurate.",
    "Pure accuracy juice right there. {san} hits bullseye.",
    "Nothing fancy, just icy-cold precision with {san}.",
    "Stockfish actually gave {san} a tiny nod of respect.",
    "Sharp! Playing {san} keeps the opponent sweating.",
    "10/10 form on {san}—no notes!"
};

const char* eval_mood_for(MoveClass mc, bool is_checkmate, bool missed_mate, bool allows_mate) {
    if (is_checkmate) return "hype";
    if (mc == MoveClass::Brilliant) return "hype";
    if (mc == MoveClass::Great || mc == MoveClass::Best) return "happy";
    if (mc == MoveClass::Excellent || mc == MoveClass::Good) return "happy";
    if (mc == MoveClass::Book) return "book";
    if (mc == MoveClass::Blunder || missed_mate || allows_mate) return "shock";
    return "sweat"; // Inaccuracy / Mistake
}

PieceType detect_hung_piece(const Board& after, const Move& played, PieceType moved_pt) {
    if (after.is_square_attacked(played.to, after.side_to_move()) &&
        !after.is_square_attacked(played.to, (after.side_to_move() == WHITE) ? BLACK : WHITE)) {
        if (piece_cp_val(moved_pt) >= 300) return moved_pt;
    }
    PieceType worst = NONE_PT;
    int worst_cp = 0;
    Color mover = (after.side_to_move() == WHITE) ? BLACK : WHITE;
    for (const auto& r : after.generate_legal_moves()) {
        if (!after.is_capture(r)) continue;
        PieceType vic = after.piece_type_at(r.to);
        if ((r.flags & 1) && vic == NONE_PT) vic = PAWN;
        PieceType att = after.piece_type_at(r.from);
        bool undef = !after.is_square_attacked(r.to, mover);
        int net = undef ? piece_cp_val(vic) : (piece_cp_val(vic) - piece_cp_val(att));
        if (net >= 250 && piece_cp_val(vic) > worst_cp) {
            worst_cp = piece_cp_val(vic);
            worst = vic;
        }
    }
    return worst;
}

bool opp_has_mate_in_one(const Board& after) {
    for (const auto& r : after.generate_legal_moves()) {
        Board tmp = after;
        tmp.make_move(r);
        if (tmp.is_checkmate()) return true;
    }
    return false;
}

}  // namespace

CommentarySet generate_move_commentary(const Board& before,
                                       const Move& played,
                                       int ply,
                                       MoveClass mc,
                                       bool in_book,
                                       const EvalScore& best_eval_white,
                                       const EvalScore& after_eval_white,
                                       const std::string& best_uci,
                                       const std::string& best_san,
                                       const std::vector<std::string>& best_pv_uci,
                                       const std::string& factual_reason) {
    Color mover = before.side_to_move();
    PieceType moved_pt = (played.promo != NONE_PT)
                             ? static_cast<PieceType>(played.promo)
                             : before.piece_type_at(played.from);
    PieceType cap_pt = before.piece_type_at(played.to);
    if ((played.flags & 1) && cap_pt == NONE_PT) cap_pt = PAWN;

    Board after = before;
    after.make_move(played);

    bool checkmate_now = after.is_checkmate();
    double w_best = eval_to_white_win_pct(best_eval_white);
    double w_after = eval_to_white_win_pct(after_eval_white);
    double m_best = (mover == WHITE) ? w_best : (100.0 - w_best);
    double m_after = (mover == WHITE) ? w_after : (100.0 - w_after);
    double win_loss = std::max(0.0, m_best - m_after);

    bool mover_mates_best = best_eval_white.is_mate &&
                            ((mover == WHITE && best_eval_white.value > 0) ||
                             (mover == BLACK && best_eval_white.value < 0));
    bool opp_mates_after = (after_eval_white.is_mate &&
                            ((mover == WHITE && after_eval_white.value < 0) ||
                             (mover == BLACK && after_eval_white.value > 0))) ||
                           opp_has_mate_in_one(after);

    std::string played_san = before.move_to_san(played);
    std::string played_uci = before.move_to_uci(played);
    std::string motif_played = detect_pv_motif(before, {played_uci}, after_eval_white);
    std::string motif_best = best_pv_uci.empty()
                                 ? (best_uci.empty() ? "" : detect_pv_motif(before, {best_uci}, best_eval_white))
                                 : detect_pv_motif(before, best_pv_uci, best_eval_white);

    PieceType hung = (mc == MoveClass::Blunder || mc == MoveClass::Mistake)
                         ? detect_hung_piece(after, played, moved_pt)
                         : NONE_PT;

    QuipVars v;
    v.san = played_san;
    v.best = best_san.empty() ? best_uci : best_san;
    v.piece = piece_label_cap(moved_pt);
    v.cap = piece_label_cap(cap_pt);
    v.hung = (hung != NONE_PT) ? piece_label_cap(hung) : piece_label_low(moved_pt);
    v.sq = square_to_str(played.to);
    v.motif = motif_played.empty() ? motif_best : motif_played;
    v.eval = after_eval_white.display();

    uint64_t seed = before.hash() ^ (static_cast<uint64_t>(ply) * 0x9e3779b97f4a7c15ULL) ^
                    (static_cast<uint64_t>(played.from) << 8) ^ played.to;

    CommentarySet out;
    out.mood = eval_mood_for(mc, checkmate_now,
                             mover_mates_best && (mc == MoveClass::Blunder || mc == MoveClass::Mistake),
                             opp_mates_after && (mc == MoveClass::Blunder || mc == MoveClass::Mistake));
    out.fact = factual_reason;

    if (checkmate_now) {
        out.coach = pick_quip(CHECKMATE_COACH, seed, v);
        out.roast = pick_quip(CHECKMATE_ROAST, seed, v);
        return out;
    }

    if (mc == MoveClass::Book || in_book) {
        out.coach = pick_quip(BOOK_COACH, seed, v);
        out.roast = pick_quip(BOOK_ROAST, seed, v);
        return out;
    }

    if (mc == MoveClass::Brilliant) {
        out.coach = pick_quip(BRILLIANT_COACH, seed, v);
        out.roast = pick_quip(BRILLIANT_ROAST, seed, v);
        return out;
    }

    if (mc == MoveClass::Great) {
        out.coach = pick_quip(GREAT_COACH, seed, v);
        out.roast = pick_quip(GREAT_ROAST, seed, v);
        return out;
    }

    if (mc == MoveClass::Blunder || mc == MoveClass::Mistake) {
        if (opp_mates_after && !checkmate_now) {
            out.coach = pick_quip(ALLOWS_MATE_COACH, seed, v);
            out.roast = pick_quip(ALLOWS_MATE_ROAST, seed, v);
            return out;
        }
        if (mover_mates_best) {
            out.coach = pick_quip(MISSED_MATE_COACH, seed, v);
            out.roast = pick_quip(MISSED_MATE_ROAST, seed, v);
            return out;
        }
        if (hung == QUEEN) {
            out.coach = pick_quip(HUNG_QUEEN_COACH, seed, v);
            out.roast = pick_quip(HUNG_QUEEN_ROAST, seed, v);
            return out;
        }
        if (hung != NONE_PT && piece_cp_val(hung) >= 300) {
            out.coach = pick_quip(HUNG_PIECE_COACH, seed, v);
            out.roast = pick_quip(HUNG_PIECE_ROAST, seed, v);
            return out;
        }
        if (win_loss >= 28.0 && m_best >= 75.0) {
            out.coach = pick_quip(THROW_COACH, seed, v);
            out.roast = pick_quip(THROW_ROAST, seed, v);
            return out;
        }
        if (mc == MoveClass::Blunder) {
            out.coach = pick_quip(BLUNDER_COACH, seed, v);
            out.roast = pick_quip(BLUNDER_ROAST, seed, v);
            return out;
        }
        out.coach = pick_quip(MISTAKE_COACH, seed, v);
        out.roast = pick_quip(MISTAKE_ROAST, seed, v);
        return out;
    }

    if (mc == MoveClass::Inaccuracy) {
        out.coach = pick_quip(INACC_COACH, seed, v);
        out.roast = pick_quip(INACC_ROAST, seed, v);
        return out;
    }

    if (!motif_played.empty() && motif_played != "Castles" && motif_played != "Promotion") {
        out.mood = (motif_played == "Royal Fork") ? "hype" : "happy";
        out.coach = pick_quip(TACTIC_GOOD_COACH, seed, v);
        out.roast = pick_quip(TACTIC_GOOD_ROAST, seed, v);
        return out;
    }

    if (played.promo != NONE_PT) {
        out.mood = "hype";
        out.coach = pick_quip(PROMO_COACH, seed, v);
        out.roast = pick_quip(PROMO_ROAST, seed, v);
        return out;
    }

    if (played.flags & 2) {
        out.coach = pick_quip(CASTLE_COACH, seed, v);
        out.roast = pick_quip(CASTLE_ROAST, seed, v);
        return out;
    }

    if (ply <= 8 && !in_book && mc == MoveClass::Good) {
        out.coach = pick_quip(EARLY_OUT_OF_BOOK_COACH, seed, v);
        out.roast = pick_quip(EARLY_OUT_OF_BOOK_ROAST, seed, v);
        return out;
    }

    out.coach = pick_quip(BEST_COACH, seed, v);
    out.roast = pick_quip(BEST_ROAST, seed, v);
    return out;
}

CommentarySet generate_casual_move_commentary(const Board& before,
                                              const Move& played,
                                              int ply,
                                              bool in_book,
                                              bool any_book_seen_yet) {
    Board after = before;
    after.make_move(played);
    PieceType moved_pt = (played.promo != NONE_PT)
                             ? static_cast<PieceType>(played.promo)
                             : before.piece_type_at(played.from);
    PieceType hung = detect_hung_piece(after, played, moved_pt);

    std::string san = before.move_to_san(played);
    std::string uci = before.move_to_uci(played);
    std::string motif = detect_pv_motif(before, {uci}, EvalScore{false, 0});

    QuipVars v;
    v.san = san;
    v.best = san;
    v.piece = piece_label_cap(moved_pt);
    v.hung = (hung != NONE_PT) ? piece_label_cap(hung) : piece_label_low(moved_pt);
    v.sq = square_to_str(played.to);
    v.motif = motif;

    uint64_t seed = before.hash() ^ (static_cast<uint64_t>(ply) * 0x9e3779b97f4a7c15ULL) ^ played.to;

    CommentarySet out;
    if (after.is_checkmate()) {
        out.mood = "hype";
        out.coach = pick_quip(CHECKMATE_COACH, seed, v);
        out.roast = pick_quip(CHECKMATE_ROAST, seed, v);
        out.fact = "Delivers checkmate";
        return out;
    }

    if (opp_has_mate_in_one(after)) {
        out.mood = "shock";
        out.coach = pick_quip(ALLOWS_MATE_COACH, seed, v);
        out.roast = pick_quip(ALLOWS_MATE_ROAST, seed, v);
        out.fact = "Allows checkmate in 1";
        return out;
    }

    if (hung == QUEEN && before.is_square_attacked(played.to, after.side_to_move())) {
        out.mood = "shock";
        out.coach = pick_quip(HUNG_QUEEN_COACH, seed, v);
        out.roast = pick_quip(HUNG_QUEEN_ROAST, seed, v);
        out.fact = "Queen left undefended on " + v.sq;
        return out;
    }

    if (in_book) {
        out.mood = "book";
        out.coach = pick_quip(BOOK_COACH, seed, v);
        out.roast = pick_quip(BOOK_ROAST, seed, v);
        out.fact = "Standard opening theory";
        return out;
    }

    if (ply >= 3 && ply <= 8 && !in_book && any_book_seen_yet) {
        out.mood = "book";
        out.coach = pick_quip(EARLY_OUT_OF_BOOK_COACH, seed, v);
        out.roast = pick_quip(EARLY_OUT_OF_BOOK_ROAST, seed, v);
        out.fact = "Left opening book on move " + std::to_string((ply + 1) / 2);
        return out;
    }

    if (played.promo != NONE_PT) {
        out.mood = "hype";
        out.coach = pick_quip(PROMO_COACH, seed, v);
        out.roast = pick_quip(PROMO_ROAST, seed, v);
        out.fact = "Promoted pawn to " + v.piece;
        return out;
    }

    if (played.flags & 2) {
        out.mood = "happy";
        out.coach = pick_quip(CASTLE_COACH, seed, v);
        out.roast = pick_quip(CASTLE_ROAST, seed, v);
        out.fact = "Castled king to safety";
        return out;
    }

    if (!motif.empty() && motif != "Castles" && motif != "Sacrifice") {
        out.mood = (motif == "Royal Fork") ? "hype" : "happy";
        out.coach = pick_quip(TACTIC_GOOD_COACH, seed, v);
        out.roast = pick_quip(TACTIC_GOOD_ROAST, seed, v);
        out.fact = motif;
        return out;
    }

    // Quiet casual move: return empty unless hung high-value piece
    if (hung == QUEEN || hung == ROOK) {
        out.mood = "sweat";
        out.coach = pick_quip(HUNG_PIECE_COACH, seed, v);
        out.roast = pick_quip(HUNG_PIECE_ROAST, seed, v);
        out.fact = "Leaves " + v.hung + " hanging";
    }
    return out;
}

}  // namespace cs
