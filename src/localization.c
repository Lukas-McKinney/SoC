#include "localization.h"

#include <stddef.h>
#include <string.h>

struct TranslationEntry
{
    const char *english;
    const char *german;
};

static enum UiLanguage gCurrentLanguage = UI_LANGUAGE_ENGLISH;

static const struct TranslationEntry kTranslations[] = {
    {"Catan Map", "Catan-Karte"},
    {"Settlers", "Siedler"},
    {"Quick Start", "Schnellstart"},
    {"Build, trade, and test a full match flow.", "Baue, handle und teste einen kompletten Spielablauf."},
    {"Start Game", "Spiel starten"},
    {"Lobby", "Lobby"},
    {"Copy Invite", "Link kopieren"},
    {"Paste Invite", "Link einfügen"},
    {"Copied!", "Kopiert!"},
    {"New Code", "Neuer Code"},
    {"Room Code", "Raumcode"},
    {"Optional", "Optional"},
    {"Relay Address", "Relay-Adresse"},
    {"Leave the room empty for LAN play.", "Für LAN den Raumcode leer lassen."},
    {"Enter a relay address to share an invite.", "Relay-Adresse zum Einladen eingeben."},
    {"Enter a relay hostname or paste a WebSocket URL.", "Relay-Host oder WebSocket-URL eingeben."},
    {"Invalid invitation. Copy the full invite.", "Ungültiger Link. Den ganzen Link kopieren."},
    {"Use a relay hostname or IPv4 address.", "Relay-Host oder IPv4-Adresse verwenden."},
    {"Statistics", "Statistiken"},
    {"Theme", "Design"},
    {"Theme: %s", "Design: %s"},
    {"Light", "Hell"},
    {"Dark", "Dunkel"},
    {"Language", "Sprache"},
    {"Language: %s", "Sprache: %s"},
    {"Profile Name", "Profilname"},
    {"Profile: %s", "Profil: %s"},
    {"Quit", "Beenden"},
    {"Setup order is random every match.", "Die Aufbau-Reihenfolge ist in jeder Partie zufällig."},
    {"See all four seats before the match starts.", "Sieh dir alle vier Plätze an, bevor die Partie beginnt."},
    {"Click a seat to toggle Human or AI.", "Klicke auf einen Platz, um zwischen Mensch und KI zu wechseln."},
    {"Start Match", "Partie starten"},
    {"Start Hotseat", "Hotseat starten"},
    {"Cancel", "Abbrechen"},
    {"Tracked across sessions.", "Wird über mehrere Sitzungen hinweg gespeichert."},
    {"Wins and losses count single-player matches.", "Siege und Niederlagen zählen nur Einzelspieler-Partien."},
    {"Total Playtime", "Gesamtspielzeit"},
    {"Wins", "Siege"},
    {"Losses", "Niederlagen"},
    {"Win Rate", "Siegquote"},
    {"Red", "Rot"},
    {"Blue", "Blau"},
    {"Green", "Grün"},
    {"Black", "Schwarz"},
    {"Player", "Spieler"},
    {"Human", "Mensch"},
    {"AI", "KI"},
    {"Host", "Host"},
    {"You", "Du"},
    {"Remote", "Entfernt"},
    {"Waiting", "Wartet"},
    {"Connected", "Verbunden"},
    {"Ready", "Bereit"},
    {"Show", "Anzeigen"},
    {"Hide", "Verbergen"},
    {"Copy", "Kopieren"},
    {"Wood", "Holz"},
    {"Wheat", "Getreide"},
    {"Clay", "Lehm"},
    {"Sheep", "Wolle"},
    {"Stone", "Erz"},
    {"Your Color: %s", "Deine Farbe: %s"},
    {"AI Difficulty: %s", "KI-Schwierigkeitsgrad: %s"},
    {"At least one human player is required.", "Mindestens ein menschlicher Spieler ist erforderlich."},
    {"Private multiplayer supports up to 4 humans and AI.", "Privater Mehrspieler unterstützt bis zu 4 Menschen und KI."},
    {"Open on %s", "Offen auf %s"},
    {"Connected to %s", "Verbunden mit %s"},
    {"Waiting for host...", "Warte auf Host..."},
    {"Waiting for host to start the match.", "Warte darauf, dass der Host die Partie startet."},
    {"Host can start once the remote player connects.", "Der Host kann starten, sobald der andere Spieler verbunden ist."},
    {"Press Enter or click Start Match when ready.", "Druecke Enter oder klicke auf Partie starten, wenn ihr bereit seid."},
    {"Endpoint copied to clipboard.", "Adresse in die Zwischenablage kopiert."},
    {"Close", "Schließen"},
    {"Build (B)", "Bauen (B)"},
    {"Build (%c)", "Bauen (%c)"},
    {"Road", "Straße"},
    {"Wood + Clay", "Holz + Lehm"},
    {"Settlement", "Siedlung"},
    {"Wood Clay Wheat Sheep", "Holz + Lehm + Getreide + Wolle"},
    {"City", "Stadt"},
    {"2 Wheat + 3 Stone", "2 Getreide + 3 Erz"},
    {"Development", "Entwicklungskarte"},
    {"Wheat Sheep Stone", "Getreide + Wolle + Erz"},
    {"Water Trade (W)", "Seehandel (W)"},
    {"Water Trade (%c)", "Seehandel (%c)"},
    {"Player Trade (T)", "Handel mit Spielern (T)"},
    {"Player Trade (%c)", "Handel mit Spielern (%c)"},
    {"Settings (Esc)", "Optionen (Esc)"},
    {"Settings", "Optionen"},
    {"Menu", "Menü"},
    {"Light Mode", "Heller Modus"},
    {"Dark Mode", "Dunkler Modus"},
    {"Display Mode", "Anzeigemodus"},
    {"Windowed", "Fenster"},
    {"Fullscreen", "Vollbild"},
    {"Windowed mode can be resized.", "Im Fenstermodus kann die Größe geändert werden."},
    {"Switch to windowed mode to resize.", "Zum Ändern der Größe in den Fenstermodus wechseln."},
    {"AI Speed", "KI-Geschwindigkeit"},
    {"0 slow", "0 langsam"},
    {"10 instant", "10 sofort"},
    {"Game", "Spiel"},
    {"Restart Game", "Spiel neu starten"},
    {"Back to Menu", "Zum Menü"},
    {"Quit Game", "Spiel beenden"},
    {"Return to Menu", "Zum Hauptmenü"},
    {"Back to main menu?", "Zum Hauptmenü zurückkehren?"},
    {"Current progress will be lost.", "Der aktuelle Spielfortschritt geht verloren."},
    {"Confirm Restart", "Neustart bestätigen"},
    {"Restart game?", "Spiel neu starten?"},
    {"Confirm Quit", "Beenden bestätigen"},
    {"Quit game?", "Spiel beenden?"},
    {"The application will close.", "Die Anwendung wird geschlossen."},
    {"Available Water Trades", "Verfügbare Seehandelsangebote"},
    {"Give", "Geben"},
    {"Receive", "Erhalten"},
    {"Amount", "Menge"},
    {"Trade %d %s for %d %s", "Tausche %d %s gegen %d %s"},
    {"Player Trade", "Spielerhandel"},
    {"Trade With", "Handelspartner"},
    {"You Give", "Du gibst"},
    {"You Receive", "Du erhältst"},
    {"Your Amount", "Deine Menge"},
    {"Their Amount", "Menge des Gegners"},
    {"Discard Half", "Hälfte der Karten abwerfen"},
    {"%s needs to discard %d cards.", "%s muss %d Karten abwerfen."},
    {"Pass the screen, then click anywhere here.", "Gib den Bildschirm weiter und klicke dann hier."},
    {"Resource counts stay hidden until they continue.", "Die Rohstoffanzahl bleibt verborgen, bis der Spieler fortfährt."},
    {"%s must discard %d cards", "%s muss %d Karten abwerfen"},
    {"Selected %d / %d", "Ausgewählt %d / %d"},
    {"Confirm Discard", "Abwerfen bestätigen"},
    {"Steal Resource", "Rohstoff stehlen"},
    {"%s is choosing an enemy.", "%s wählt einen Gegner."},
    {"Choose one adjacent player to steal from", "Wähle einen benachbarten Spieler zum Berauben"},
    {"Your Hand", "Deine Hand"},
    {"Current Player", "Aktiver Spieler"},
    {"Victory Points", "Siegpunkte"},
    {"Development Cards", "Entwicklungskarten"},
    {"Developement Cards", "Entwicklungskarten"},
    {"Resources", "Rohstoffe"},
    {"Game Log", "Spielprotokoll"},
    {"Back to Top", "Zurück nach oben"},
    {"Opponents", "Gegner"},
    {"Players", "Spieler"},
    {"Visible VP", "Sichtbare SP"},
    {"Buy Development Card?", "Entwicklungskarte kaufen?"},
    {"Cost: Wheat + Sheep + Stone", "Kosten: Getreide + Wolle + Erz"},
    {"%d cards left in deck", "%d Karten im Stapel"},
    {"Confirm Buy", "Kauf bestätigen"},
    {"Use %s?", "%s verwenden?"},
    {"Move the thief and steal 1 random card.", "Bewege den Räuber und stiehl eine zufällige Karte."},
    {"You can still roll this turn afterward.", "Du kannst danach in diesem Zug noch würfeln."},
    {"Place up to 2 roads for free.", "Baue bis zu 2 Straßen kostenlos."},
    {"The board will switch into road placement mode.", "Das Spielfeld wechselt in den Straßenbau-Modus."},
    {"Choose 2 resources to take from the bank.", "Wähle 2 Rohstoffe aus der Bank."},
    {"First Resource", "Erster Rohstoff"},
    {"Second Resource", "Zweiter Rohstoff"},
    {"Choose 1 resource. Every opponent gives you that type.", "Wähle 1 Rohstoff. Jeder Gegner gibt dir diesen Rohstoff."},
    {"Target Resource", "Zielrohstoff"},
    {"Victory point cards are counted automatically.", "Siegpunktkarten werden automatisch gezählt."},
    {"Development cards can't be played the turn you buy them.\nOnly 1 development card can be played per turn.", "Entwicklungskarten können nicht im Zug gespielt werden, in dem sie gekauft wurden.\nPro Zug darf nur eine Entwicklungskarte gespielt werden."},
    {"%s accepts your trade.", "%s akzeptiert dein Handelsangebot."},
    {"%s declines the trade.", "%s lehnt dein Handelsangebot ab."},
    {"Confirm Use", "Verwendung bestätigen"},
    {"Gain Resources", "Rohstoffe erhalten"},
    {"Claim Resource", "Rohstoff nehmen"},
    {"Place Roads", "Straßen bauen"},
    {"Turn", "Zug"},
    {"Game Over", "Spiel vorbei"},
    {"%d victory points", "%d Siegpunkte"},
    {"Show Board", "Spielfeld zeigen"},
    {"Show End Screen", "Endbildschirm zeigen"},
    {"Board is locked", "Spielfeld gesperrt"},
    {"Board view active", "Spielfeldansicht aktiv"},
    {"Use the overlay buttons", "Nutze die Overlay-Schaltflächen"},
    {"to restart or return", "zum Neustarten oder Zurückkehren"},
    {"Setup Phase", "Aufbauphase"},
    {"Place 1 road", "1 Straße bauen"},
    {"Place 1 settlement", "1 Siedlung bauen"},
    {"Round %d / 8", "Runde %d / 8"},
    {"Dice", "Würfel"},
    {"Discard Cards", "Karten abwerfen"},
    {"Waiting for AI discard", "Warte auf KI-Abwurf"},
    {"%s is up next", "%s ist als Nächstes dran"},
    {"Pass to %s", "Weitergeben an %s"},
    {"Click or press Space when ready", "Zum Fortfahren klicken oder Leertaste drücken"},
    {"Pass the screen to continue", "Bildschirm weitergeben"},
    {"Choose %d cards to discard", "Wähle %d Karten zum Abwerfen"},
    {"Move Thief", "Räuber bewegen"},
    {"Select a land tile", "Wähle ein Landfeld"},
    {"before ending turn", "bevor du den Zug beendest"},
    {"%s is choosing", "%s wählt"},
    {"an enemy", "einen Gegner"},
    {"Choose one adjacent", "Wähle einen benachbarten"},
    {"player to rob", "Spieler zum Berauben"},
    {"Rolling...", "Würfeln..."},
    {"Roll the dice first.", "Wuerfle zuerst."},
    {"Choose what to do next.", "Wähle deine nächste Aktion."},
    {"Roll Dice (Enter)", "Würfeln (Enter)"},
    {"Roll Dice (%c)", "Würfeln (%c)"},
    {"End Turn", "Zug beenden"},
    {"Unclaimed", "Unbeansprucht"},
    {"Knight", "Ritter"},
    {"Victory Point", "Siegpunkt"},
    {"Road Building", "Straßenbau"},
    {"Year of Plenty", "Erfindung"},
    {"Monopoly", "Monopol"},
    {"Playtime %s", "Spielzeit %s"},
    {"Match length %s", "Partiedauer %s"},
    {"Total playtime %s", "Gesamtspielzeit %s"},
    {"You won", "Du hast gewonnen"},
    {"You lost", "Du hast verloren"},
    {"%s won", "%s hat gewonnen"},
    {"You reached 10 points", "Du hast 10 Siegpunkte erreicht"},
    {"%s reaches 10 points", "%s erreicht 10 Siegpunkte"},
    {"Longest Road", "Längste Handelsstraße"},
    {"Largest Army", "Größte Rittermacht"},
    {"2 Victory Points", "2 Siegpunkte"},
    {"Road length: %d", "Straßenlänge: %d"},
    {"Need 5-road chain", "Benötigt eine Straßenkette mit Länge 5"},
    {"Need 3 knights", "Benötigt 3 Ritter"},
    {"Played knights: %d", "Gespielte Ritter: %d"},
    {"%d left", "%d übrig"},
    {"English", "English"},
    {"German", "Deutsch"},
    {"Easy", "Einfach"},
    {"Medium", "Mittel"},
    {"Hard", "Schwer"},
    {"VP", "SP"},
    {"Your turn.", "Du bist am Zug."},
    {"You rolled %d.", "Du hast %d gewürfelt."},
    {"Your turn. You got %s.", "Du bist am Zug. Du hast %s erhalten."},
    {"You got %s.", "Du hast %s erhalten."},
    {"%s got %s.", "%s hat %s erhalten."},
    {"No resources distributed.", "Es wurden keine Rohstoffe verteilt."},
    {"%s stole %s.", "%s hat %s gestohlen."},
    {"Lost %s.", "%s verloren."},
    {"A player", "Ein Spieler"},
    {"Waiting for remote player...", "Warte auf den anderen Spieler..."},
    {"Connecting to host...", "Verbinde mit Host..."},
    {"Syncing match state...", "Synchronisiere Spielstatus..."},
    {"Match starting...", "Partie startet..."},
    {"Private multiplayer connected", "Privates Mehrspielerspiel verbunden"},
    {"Disconnected from remote player", "Verbindung zum anderen Spieler getrennt"},
    {"Private multiplayer error", "Fehler im privaten Mehrspielerspiel"},
    {"Remote player connected.", "Anderer Spieler verbunden."},
    {"Connected to host.", "Mit Host verbunden."},
    {"Remote player disconnected.", "Anderer Spieler getrennt."},
    {"Action rejected by host.", "Aktion vom Host abgelehnt."},
    {"Remote player trade offers are not available yet.", "Handelsangebote mit entfernten Spielern sind noch nicht verfügbar."},
    {"Restart is not available during private multiplayer.", "Neustart ist im privaten Mehrspielermodus nicht verfügbar."},
    {"Only the host can restart private multiplayer.", "Nur der Host kann das private Mehrspielerspiel neu starten."},
    {"Show Multiplayer Info", "Mehrspieler-Info anzeigen"},
    {"Hide Multiplayer Info", "Mehrspieler-Info ausblenden"},
    {"Host waits for one remote player.", "Host wartet auf einen entfernten Spieler."},
    {"Client follows host-authoritative state.", "Client folgt dem vom Host vorgegebenen Spielstand."},
    {"Trade offers support accept and decline.", "Handelsangebote unterstützen Annehmen und Ablehnen."},
    {"Trade offer sent to host.", "Handelsangebot an den Host gesendet."},
    {"Trade offer sent to remote player.", "Handelsangebot an den anderen Spieler gesendet."},
    {"Incoming Trade Offer", "Eingehendes Handelsangebot"},
    {"From %s", "Von %s"},
    {"Accept", "Annehmen"},
    {"Decline", "Ablehnen"},
    {"Accept or decline this offer.", "Nimm dieses Angebot an oder lehne es ab."},
    {"Remote trade offer received.", "Handelsangebot vom anderen Spieler erhalten."},
    {"Trade offer received.", "Handelsangebot erhalten."},
    {"Remote player accepted your trade.", "Der andere Spieler hat deinen Handel angenommen."},
    {"Remote player declined your trade.", "Der andere Spieler hat deinen Handel abgelehnt."},
    {"Host accepted your trade.", "Der Host hat deinen Handel angenommen."},
    {"Host declined your trade.", "Der Host hat deinen Handel abgelehnt."},
    {"Trade failed on host.", "Handel beim Host fehlgeschlagen."},
    {"Host address is too long.", "Die Host-Adresse ist zu lang."},
    {"Press Ctrl+V to paste.", "Drücke Strg+V zum Einfügen."},
    {"Quick checks:", "Schnellcheck:"},
    {"1) Host clicked Open Lobby.", "1) Host hat auf Lobby oeffnen geklickt."},
    {"2) Use host LAN IP on same network.", "2) Host-LAN-IP im selben Netzwerk verwenden."},
    {"3) Allow app through host firewall.", "3) App in der Host-Firewall zulassen."},
    {"Likely issue: check address, port, and firewall.", "Vermutliche Ursache: Adresse, Port oder Firewall prüfen."},
    {"Likely issue: version mismatch between host and client.", "Vermutliche Ursache: Versionskonflikt zwischen Host und Client."},
    {"Likely issue: use host LAN IP, not localhost.", "Vermutliche Ursache: Host-LAN-IP statt localhost verwenden."},
    {"Likely issue: blocked by firewall or network.", "Vermutliche Ursache: Durch Firewall oder Netzwerk blockiert."},
    {"Likely issue: host address or port is incorrect.", "Vermutliche Ursache: Host-Adresse oder Port ist falsch."},
    {"Likely issue: host is unavailable.", "Vermutliche Ursache: Host ist nicht erreichbar."},
    {"Trade offer received. Press Y to accept or N to decline.", "Handelsangebot erhalten. Drücke Y zum Annehmen oder N zum Ablehnen."},
    {"Trade accepted.", "Handel angenommen."},
    {"Trade declined.", "Handel abgelehnt."},
    {"Multiplayer", "Mehrspieler"},
    {"Multiplayer Options", "Mehrspieleroptionen"},
    {"Road placed.", "Straße gebaut."},
    {"Settlement placed.", "Siedlung gebaut."},
    {"City built.", "Stadt gebaut."},
    {"%s built a road.", "%s hat eine Straße gebaut."},
    {"%s built a settlement.", "%s hat eine Siedlung gebaut."},
    {"%s built a city.", "%s hat eine Stadt gebaut."},
    {"Cards discarded.", "Karten abgeworfen."},
    {"%s discarded cards.", "%s hat Karten abgeworfen."},
    {"Thief moved.", "Räuber bewegt."},
    {"%s moved the thief.", "%s hat den Räuber bewegt."},
    {"%s stole from %s.", "%s hat von %s gestohlen."},
    {"Bought %s.", "%s gekauft."},
    {"Development card bought.", "Entwicklungskarte gekauft."},
    {"%s bought a development card.", "%s hat eine Entwicklungskarte gekauft."},
    {"Played %s.", "%s gespielt."},
    {"%s played %s.", "%s hat %s gespielt."},
    {"Trade completed.", "Handel abgeschlossen."},
    {"%s traded with the bank.", "%s hat mit der Bank gehandelt."},
    {"%s traded with %s.", "%s hat mit %s gehandelt."},
    {"%s rolled %d.", "%s hat %d gewürfelt."},
    {"Move the thief\nand steal\n1 random card.", "Bewege den\nRäuber und stiehl\neine Karte."},
    {"Worth 1 hidden\nvictory point\nat the end.", "Wert 1\nversteckter\nSiegpunkt."},
    {"Place 2 roads\nfor free.", "Baue 2 Straßen\nkostenlos."},
    {"Take any\n2 resources\nfrom the bank.", "Nimm beliebige\n2 Rohstoffe\naus der Bank."},
    {"Choose 1 resource.\nAll opponents give\nyou that type.", "Wähle 1 Rohstoff.\nAlle Gegner geben\ndir diesen."}};

void locSetLanguage(enum UiLanguage language)
{
    if (language < UI_LANGUAGE_ENGLISH || language >= UI_LANGUAGE_COUNT)
    {
        language = UI_LANGUAGE_ENGLISH;
    }

    gCurrentLanguage = language;
}

enum UiLanguage locGetLanguage(void)
{
    return gCurrentLanguage;
}

const char *loc(const char *englishText)
{
    if (englishText == NULL || englishText[0] == '\0' || gCurrentLanguage == UI_LANGUAGE_ENGLISH)
    {
        return englishText == NULL ? "" : englishText;
    }

    for (size_t i = 0; i < sizeof(kTranslations) / sizeof(kTranslations[0]); i++)
    {
        if (strcmp(kTranslations[i].english, englishText) == 0)
        {
            return kTranslations[i].german;
        }
    }

    return englishText;
}

const char *locLanguageDisplayName(enum UiLanguage language)
{
    switch (language)
    {
    case UI_LANGUAGE_GERMAN:
        return "Deutsch";
    case UI_LANGUAGE_ENGLISH:
    default:
        return "English";
    }
}

const char *locLanguageConfigName(enum UiLanguage language)
{
    switch (language)
    {
    case UI_LANGUAGE_GERMAN:
        return "german";
    case UI_LANGUAGE_ENGLISH:
    default:
        return "english";
    }
}

bool locParseLanguage(const char *value, enum UiLanguage *language)
{
    if (value == NULL || language == NULL)
    {
        return false;
    }

    if (strcmp(value, "english") == 0)
    {
        *language = UI_LANGUAGE_ENGLISH;
        return true;
    }
    if (strcmp(value, "german") == 0)
    {
        *language = UI_LANGUAGE_GERMAN;
        return true;
    }

    return false;
}

const char *locPlayerName(enum PlayerType player)
{
    switch (player)
    {
    case PLAYER_RED:
        return loc("Red");
    case PLAYER_BLUE:
        return loc("Blue");
    case PLAYER_GREEN:
        return loc("Green");
    case PLAYER_BLACK:
        return loc("Black");
    case PLAYER_NONE:
    default:
        return loc("Player");
    }
}

const char *locResourceName(enum ResourceType resource)
{
    switch (resource)
    {
    case RESOURCE_WOOD:
        return loc("Wood");
    case RESOURCE_WHEAT:
        return loc("Wheat");
    case RESOURCE_CLAY:
        return loc("Clay");
    case RESOURCE_SHEEP:
        return loc("Sheep");
    case RESOURCE_STONE:
        return loc("Stone");
    default:
        return "";
    }
}

const char *locResourceShort(enum ResourceType resource)
{
    if (gCurrentLanguage == UI_LANGUAGE_GERMAN)
    {
        switch (resource)
        {
        case RESOURCE_WOOD:
            return "Ho";
        case RESOURCE_WHEAT:
            return "Ge";
        case RESOURCE_CLAY:
            return "Le";
        case RESOURCE_SHEEP:
            return "Wo";
        case RESOURCE_STONE:
            return "Er";
        default:
            return "";
        }
    }

    switch (resource)
    {
    case RESOURCE_WOOD:
        return "Wd";
    case RESOURCE_WHEAT:
        return "Wh";
    case RESOURCE_CLAY:
        return "Cl";
    case RESOURCE_SHEEP:
        return "Sh";
    case RESOURCE_STONE:
        return "St";
    default:
        return "";
    }
}

const char *locPortResourceShort(enum ResourceType resource)
{
    if (gCurrentLanguage == UI_LANGUAGE_GERMAN)
    {
        switch (resource)
        {
        case RESOURCE_WOOD:
            return "H";
        case RESOURCE_WHEAT:
            return "G";
        case RESOURCE_CLAY:
            return "L";
        case RESOURCE_SHEEP:
            return "W";
        case RESOURCE_STONE:
            return "E";
        default:
            return "";
        }
    }

    switch (resource)
    {
    case RESOURCE_WOOD:
        return "W";
    case RESOURCE_WHEAT:
        return "H";
    case RESOURCE_CLAY:
        return "C";
    case RESOURCE_SHEEP:
        return "S";
    case RESOURCE_STONE:
        return "O";
    default:
        return "";
    }
}

const char *locDevelopmentCardTitle(enum DevelopmentCardType type)
{
    if (gCurrentLanguage == UI_LANGUAGE_GERMAN)
    {
        switch (type)
        {
        case DEVELOPMENT_CARD_KNIGHT:
            return "Ritter";
        case DEVELOPMENT_CARD_VICTORY_POINT:
            return "Siegpunkt";
        case DEVELOPMENT_CARD_ROAD_BUILDING:
            return "Strassenbau";
        case DEVELOPMENT_CARD_YEAR_OF_PLENTY:
            return "Erfindung";
        case DEVELOPMENT_CARD_MONOPOLY:
            return "Monopol";
        default:
            return "Entwicklungskarte";
        }
    }

    switch (type)
    {
    case DEVELOPMENT_CARD_KNIGHT:
        return "Knight";
    case DEVELOPMENT_CARD_VICTORY_POINT:
        return "Victory Point";
    case DEVELOPMENT_CARD_ROAD_BUILDING:
        return "Road Building";
    case DEVELOPMENT_CARD_YEAR_OF_PLENTY:
        return "Year of Plenty";
    case DEVELOPMENT_CARD_MONOPOLY:
        return "Monopoly";
    default:
        return "Development";
    }
}

const char *locDevelopmentCardDescription(enum DevelopmentCardType type)
{
    if (gCurrentLanguage == UI_LANGUAGE_GERMAN)
    {
        switch (type)
        {
        case DEVELOPMENT_CARD_KNIGHT:
            return "Bewege den\nRaeuber und stiehl\neine Karte.";
        case DEVELOPMENT_CARD_VICTORY_POINT:
            return "Wert 1\nversteckter\nSiegpunkt.";
        case DEVELOPMENT_CARD_ROAD_BUILDING:
            return "Baue 2 Strassen\nkostenlos.";
        case DEVELOPMENT_CARD_YEAR_OF_PLENTY:
            return "Nimm beliebige\n2 Rohstoffe\naus der Bank.";
        case DEVELOPMENT_CARD_MONOPOLY:
            return "Waehle 1 Rohstoff.\nAlle Gegner geben\ndir diesen.";
        default:
            return "";
        }
    }

    switch (type)
    {
    case DEVELOPMENT_CARD_KNIGHT:
        return "Move the thief\nand steal\n1 random card.";
    case DEVELOPMENT_CARD_VICTORY_POINT:
        return "Worth 1 hidden\nvictory point\nat the end.";
    case DEVELOPMENT_CARD_ROAD_BUILDING:
        return "Place 2 roads\nfor free.";
    case DEVELOPMENT_CARD_YEAR_OF_PLENTY:
        return "Take any\n2 resources\nfrom the bank.";
    case DEVELOPMENT_CARD_MONOPOLY:
        return "Choose 1 resource.\nAll opponents give\nyou that type.";
    default:
        return "";
    }
}

const char *locAiDifficultyLabel(enum AiDifficulty difficulty)
{
    switch (difficulty)
    {
    case AI_DIFFICULTY_EASY:
        return loc("Easy");
    case AI_DIFFICULTY_MEDIUM:
        return loc("Medium");
    case AI_DIFFICULTY_HARD:
        return loc("Hard");
    default:
        return loc("Easy");
    }
}
