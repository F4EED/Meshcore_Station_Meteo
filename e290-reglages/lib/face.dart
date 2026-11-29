/// Réponse CLI du compagnon : dernière ligne, sans le préfixe « > ».
String cleanCli(String reply) {
  final lines = reply.split(RegExp(r'[\r\n]+')).map((line) => line.trim()).where((line) => line.isNotEmpty).toList();
  if (lines.isEmpty) return '';
  var text = lines.last;
  if (text.startsWith('> ')) text = text.substring(2).trim();
  return text;
}

/// Le firmware répond `large` ou `complet`. L'écran simple est `large`,
/// et c'est aussi le choix quand la réponse ne dit pas `complet`.
String faceFromCli(String reply) {
  return cleanCli(reply) == 'complet' ? 'complet' : 'simple';
}

/// `simple` part en `affiche large`, le nom que le firmware connaît.
String faceCommand(String face) {
  return face == 'complet' ? 'affiche complet' : 'affiche large';
}
