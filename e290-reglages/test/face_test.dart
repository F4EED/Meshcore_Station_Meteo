import 'package:e290_reglages/face.dart';
import 'package:flutter_test/flutter_test.dart';

void main() {
  test('l’affichage simple est le choix par défaut', () {
    expect(faceFromCli(''), 'simple');
    expect(faceFromCli('large'), 'simple');
    expect(faceFromCli('> large'), 'simple');
    expect(faceCommand('simple'), 'affiche large');
  });

  test('complet reste le second écran', () {
    expect(faceFromCli('complet'), 'complet');
    expect(faceFromCli('> affiche\ncomplet'), 'complet');
    expect(faceCommand('complet'), 'affiche complet');
  });
}
