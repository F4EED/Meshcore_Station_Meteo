#pragma once

#include "MeteoBook.h"

#include <helpers/ui/UIScreen.h>

#include <stddef.h>
#include <stdint.h>

class UITask;
class MyMesh;

namespace mesh {
class Packet;
class GroupChannel;
}

// Le Wi-Fi n'est pas compilé ici. On n'appelle pas WiFi.mode() : cela
// démarre la pile radio et bloque ensuite le Bluetooth, écran figé sur Loading.
void meteoPreparePower();

// Écrit une étape de démarrage sur l'écran et le port USB.
void meteoBootNote(const char* stage);

// Après le chargement des préférences : radio, région, canal, historique.
void meteoApplyStationRadio(MyMesh& mesh);

void meteoNoteText(const char* text, const mesh::Packet* pkt);
void meteoNoteData(const mesh::GroupChannel& channel, const mesh::Packet* pkt, uint16_t data_type,
                   const uint8_t* data, size_t len);
void meteoNoteContact(const char* name, const uint8_t* pub, int pub_len, uint8_t type);
bool meteoConsumeRefresh();

// Commande Bluetooth `affiche`, `affiche large` ou `affiche complet`.
// Vrai si la commande est reconnue. La réponse tient dans reply.
bool meteoHandleCli(const char* text, char* reply);

// Écran d'accueil. Clic : grandeur suivante. Double clic : précédente.
// Appui long : liste des capteurs. Bouton GPIO21 : capteur suivant,
// ou validation dans la liste.
class MeteoScreen : public UIScreen {
 public:
  explicit MeteoScreen(UITask* task);

  int render(DisplayDriver& display) override;
  bool handleInput(char key) override;
  void poll() override;

 private:
  UITask* task_;
  int page_;
  int cursor_;
  bool bt_known_;
  bool bt_on_;

  int renderDash(DisplayDriver& display);
  int renderLarge(DisplayDriver& display);
  int renderList(DisplayDriver& display);
  uint32_t nowUnix() const;
};
