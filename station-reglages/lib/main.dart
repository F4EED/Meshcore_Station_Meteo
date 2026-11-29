import 'dart:async';
import 'dart:typed_data';

import 'package:flutter/material.dart';
import 'package:flutter_blue_plus/flutter_blue_plus.dart';
import 'package:geolocator/geolocator.dart';
import 'package:package_info_plus/package_info_plus.dart';
import 'package:permission_handler/permission_handler.dart';

import 'station_copies.dart';

const _uart = '6e400001-b5a3-f393-e0a9-e50e24dcca9e';
const _rx = '6e400002-b5a3-f393-e0a9-e50e24dcca9e';
const _tx = '6e400003-b5a3-f393-e0a9-e50e24dcca9e';

const _bandNames = ['temp', 'humidity', 'pressure', 'gas', 'iaq', 'co2', 'frost', 'fire', 'smoke'];
const _bandLabels = ['Température', 'Humidité', 'Pression', 'Gaz', 'IAQ', 'eCO2', 'Gel', 'Feu', 'Fumée'];
const _bandHints = ['moy', 'low', 'high', 'veryLow', 'warnLow', 'warnHigh', 'veryHigh'];

const _ink = Color(0xFF1C1917);
const _muted = Color(0xFF6F6A64);
const _line = Color(0xFFE3DFD6);
const _paper = Color(0xFFF7F6F3);
const _panel = Color(0xFFFFFFFF);

final ThemeData _theme = ThemeData(
  useMaterial3: true,
  scaffoldBackgroundColor: _paper,
  colorScheme: const ColorScheme.light(
    primary: Color(0xFF1C3D4E),
    onPrimary: Colors.white,
    surface: _panel,
    onSurface: _ink,
    outline: _line,
  ),
  appBarTheme: const AppBarTheme(
    backgroundColor: _panel,
    foregroundColor: _ink,
    elevation: 0,
    scrolledUnderElevation: 0,
    centerTitle: false,
  ),
  dividerColor: _line,
  inputDecorationTheme: const InputDecorationTheme(
    isDense: true,
    filled: true,
    fillColor: _panel,
    labelStyle: TextStyle(fontSize: 12, color: _muted),
    floatingLabelStyle: TextStyle(fontSize: 12, color: _ink),
    contentPadding: EdgeInsets.symmetric(horizontal: 10, vertical: 10),
    border: OutlineInputBorder(borderRadius: BorderRadius.all(Radius.circular(2)), borderSide: BorderSide(color: _line)),
    enabledBorder: OutlineInputBorder(borderRadius: BorderRadius.all(Radius.circular(2)), borderSide: BorderSide(color: _line)),
    focusedBorder: OutlineInputBorder(borderRadius: BorderRadius.all(Radius.circular(2)), borderSide: BorderSide(color: _ink)),
  ),
  filledButtonTheme: FilledButtonThemeData(
    style: FilledButton.styleFrom(
      elevation: 0,
      backgroundColor: const Color(0xFF1C3D4E),
      foregroundColor: Colors.white,
      minimumSize: const Size(0, 36),
      padding: const EdgeInsets.symmetric(horizontal: 14),
      shape: const RoundedRectangleBorder(borderRadius: BorderRadius.all(Radius.circular(2))),
      textStyle: const TextStyle(fontSize: 13, fontWeight: FontWeight.w600),
    ),
  ),
  outlinedButtonTheme: OutlinedButtonThemeData(
    style: OutlinedButton.styleFrom(
      foregroundColor: _ink,
      minimumSize: const Size(0, 34),
      padding: const EdgeInsets.symmetric(horizontal: 12),
      side: const BorderSide(color: _line),
      shape: const RoundedRectangleBorder(borderRadius: BorderRadius.all(Radius.circular(2))),
      textStyle: const TextStyle(fontSize: 13, fontWeight: FontWeight.w500),
    ),
  ),
  textButtonTheme: TextButtonThemeData(
    style: TextButton.styleFrom(
      foregroundColor: const Color(0xFF1C3D4E),
      textStyle: const TextStyle(fontSize: 13, fontWeight: FontWeight.w600),
    ),
  ),
);

void main() {
  runApp(const StationSetupApp());
}

class StationSetupApp extends StatelessWidget {
  const StationSetupApp({super.key});

  @override
  Widget build(BuildContext context) {
    return MaterialApp(
      title: 'MC-Conf_MTO',
      theme: _theme,
      home: const SetupPage(),
    );
  }
}

class SetupPage extends StatefulWidget {
  const SetupPage({super.key});

  @override
  State<SetupPage> createState() => _SetupPageState();
}

class _SetupPageState extends State<SetupPage> {
  final _frames = StreamController<Uint8List>.broadcast();
  final _seen = <String, ScanResult>{};
  final _name = TextEditingController();
  final _lat = TextEditingController();
  final _lon = TextEditingController();
  final _password = TextEditingController();
  final _freq = TextEditingController();
  final _bw = TextEditingController();
  final _sf = TextEditingController();
  final _cr = TextEditingController();
  final _txPower = TextEditingController();
  final _duty = TextEditingController();
  final _advertMin = TextEditingController();
  final _floodHours = TextEditingController();
  final _copyName = TextEditingController();
  final _bands = [
    for (var i = 0; i < _bandNames.length; i++) [for (var j = 0; j < 7; j++) TextEditingController()],
  ];
  List<StationCopy> _copies = [];

  StreamSubscription<List<ScanResult>>? _scanSub;
  StreamSubscription<List<int>>? _notifySub;
  StreamSubscription<BluetoothConnectionState>? _linkSub;
  BluetoothDevice? _link;
  BluetoothCharacteristic? _write;
  String _status = 'En attente de la station.';
  String _peer = '';
  String _appVersion = '';
  String _stationVer = '';
  String _clock = '—';
  String _gps = '—';
  String _note = '';
  bool _busy = false;
  bool _cad = false;
  bool _loaded = false;
  String _face = '';

  @override
  void initState() {
    super.initState();
    CopyStore.load().then((copies) {
      if (mounted) setState(() => _copies = copies);
    });
    PackageInfo.fromPlatform().then((info) {
      if (mounted) setState(() => _appVersion = '${info.version}+${info.buildNumber}');
    });
  }

  @override
  void dispose() {
    _scanSub?.cancel();
    _notifySub?.cancel();
    _linkSub?.cancel();
    _link?.disconnect();
    _frames.close();
    for (final controller in [_name, _lat, _lon, _password, _freq, _bw, _sf, _cr, _txPower, _duty, _advertMin, _floodHours, _copyName]) {
      controller.dispose();
    }
    for (final row in _bands) {
      for (final controller in row) {
        controller.dispose();
      }
    }
    super.dispose();
  }

  String _deviceLabel(ScanResult result) {
    final adv = result.advertisementData.advName;
    if (adv.isNotEmpty) return adv;
    if (result.device.platformName.isNotEmpty) return result.device.platformName;
    return result.device.remoteId.str;
  }

  bool _isStation(ScanResult result) {
    final name = _deviceLabel(result).toLowerCase();
    if (name.contains('station') || name.startsWith('meshcore')) return true;
    for (final service in result.advertisementData.serviceUuids) {
      if (service.str.toLowerCase() == _uart) return true;
    }
    return false;
  }

  Future<void> _scan() async {
    final scan = await Permission.bluetoothScan.request();
    final connect = await Permission.bluetoothConnect.request();
    if (!scan.isGranted || !connect.isGranted) {
      setState(() => _status = 'Autorise le Bluetooth pour chercher la station.');
      return;
    }
    setState(() {
      _seen.clear();
      _status = 'Recherche de MeshCore-Station…';
    });
    await FlutterBluePlus.stopScan();
    _scanSub ??= FlutterBluePlus.scanResults.listen((results) {
      for (final result in results) {
        if (!_isStation(result)) continue;
        _seen[result.device.remoteId.str] = result;
      }
      if (mounted) setState(() {});
    });
    await FlutterBluePlus.startScan(timeout: const Duration(seconds: 8));
    if (mounted) {
      setState(() => _status = _seen.isEmpty
          ? 'Aucune station. Une liaison déjà ouverte la masque.'
          : 'Choisis MeshCore-Station. L’appairage utilise le code 123456.');
    }
  }

  Future<void> _connect(BluetoothDevice device, String label) async {
    setState(() {
      _busy = true;
      _status = 'Connexion à $label…';
    });
    try {
      await FlutterBluePlus.stopScan();
      _link = device;
      await device.connect(license: License.nonprofit, timeout: const Duration(seconds: 20));
      _linkSub?.cancel();
      _linkSub = device.connectionState.listen((state) {
        if (!mounted || state != BluetoothConnectionState.disconnected || _write == null || _link != device) return;
        _write = null;
        _link = null;
        _notifySub?.cancel();
        _notifySub = null;
        setState(() {
          _peer = '';
          _stationVer = '';
          _face = '';
          _status = 'Bluetooth fermé. La station est libre.';
        });
      });
      if (mounted) setState(() => _status = 'Appairage, code 123456…');
      await device.createBond(pin: Uint8List.fromList('123456'.codeUnits));
      final services = await device.discoverServices();
      BluetoothCharacteristic? write;
      BluetoothCharacteristic? notify;
      for (final service in services) {
        if (service.uuid.str.toLowerCase() != _uart) continue;
        for (final characteristic in service.characteristics) {
          final id = characteristic.uuid.str.toLowerCase();
          if (id == _rx) write = characteristic;
          if (id == _tx) notify = characteristic;
        }
      }
      if (write == null || notify == null) throw StateError('Service UART introuvable');
      await notify.setNotifyValue(true);
      _notifySub?.cancel();
      _notifySub = notify.onValueReceived.listen((value) {
        if (value.isNotEmpty) _frames.add(Uint8List.fromList(value));
      });
      _write = write;
      _peer = '$label\n${device.remoteId.str}';
      await _send(Uint8List.fromList([22, 1]));
      await _send(Uint8List.fromList([1, 1, 0, 0, 0, 0, 0, 0, ...'ReglageStation'.codeUnits, 0]));
      setState(() => _status = 'Lecture des valeurs actuelles…');
      await _reload();
      if (mounted) {
        setState(() => _status = _face.isNotEmpty ? 'Compagnon relié. L’écran se règle ici.' : 'Valeurs actuelles lues sur la station.');
      }
    } catch (error) {
      final link = _link;
      _link = null;
      _write = null;
      _peer = '';
      _stationVer = '';
      if (link != null) {
        try {
          await link.disconnect();
        } catch (_) {}
      }
      if (mounted) setState(() => _status = 'Connexion impossible : $error');
    } finally {
      if (mounted) setState(() => _busy = false);
    }
  }

  Future<void> _disconnect() async {
    final link = _link;
    _write = null;
    _link = null;
    _peer = '';
    _stationVer = '';
    await _notifySub?.cancel();
    _notifySub = null;
    await _linkSub?.cancel();
    _linkSub = null;
    if (link != null) {
      try {
        await link.disconnect();
      } catch (_) {}
    }
    if (mounted) {
      setState(() => _status = 'Bluetooth fermé. La station est libre.');
    }
  }

  Future<void> _send(Uint8List frame) async {
    final write = _write;
    if (write == null) throw StateError('Pas connecté');
    await write.write(frame, withoutResponse: write.properties.writeWithoutResponse);
  }

  Future<Uint8List> _wait(bool Function(Uint8List frame) match) {
    return _frames.stream.firstWhere(match).timeout(const Duration(seconds: 4));
  }

  Future<String> _cli(String command) async {
    final pending = _wait((frame) => frame.isNotEmpty && frame[0] == 29);
    await _send(Uint8List.fromList([66, ...command.codeUnits, 0]));
    final frame = await pending;
    return frame.length <= 1 ? '' : String.fromCharCodes(frame.sublist(1)).trim();
  }

  String _valueOf(String reply) {
    final text = reply.startsWith('> ') ? reply.substring(2) : reply;
    final lower = text.toLowerCase();
    if (lower.startsWith('err') || lower.startsWith('??')) {
      throw StateError(text);
    }
    return text;
  }

  Future<void> _setFace(String mode) async {
    final reply = await _cli('affiche $mode');
    final text = reply.startsWith('> ') ? reply.substring(2).trim() : reply.trim();
    if (text == 'large' || text == 'complet') _face = text;
    _note = text;
  }

  Future<void> _reload() async {
    final clockWait = _wait((frame) => frame.isNotEmpty && frame[0] == 9 && frame.length >= 5);
    await _send(Uint8List.fromList([5]));
    final clock = await clockWait;
    final seconds = ByteData.sublistView(clock, 1, 5).getUint32(0, Endian.little);
    final at = DateTime.fromMillisecondsSinceEpoch(seconds * 1000, isUtc: true).toLocal();
    String two(int n) => n.toString().padLeft(2, '0');
    _clock = '${two(at.day)}/${two(at.month)}/${at.year} ${two(at.hour)}:${two(at.minute)}:${two(at.second)}';
    String face = '';
    try {
      final reply = await _cli('affiche');
      final text = reply.startsWith('> ') ? reply.substring(2).trim() : reply.trim();
      if (text == 'large' || text == 'complet') face = text;
    } catch (_) {}
    _face = face;
    if (face.isNotEmpty) {
      try {
        _stationVer = _valueOf(await _cli('ver'));
      } catch (_) {
        _stationVer = '';
      }
      _loaded = true;
      if (mounted) setState(() {});
      return;
    }
    _name.text = _valueOf(await _cli('get name'));
    _lat.text = _valueOf(await _cli('get lat'));
    _lon.text = _valueOf(await _cli('get lon'));
    final radio = _valueOf(await _cli('get radio')).split(',');
    if (radio.length >= 4) {
      _freq.text = radio[0];
      _bw.text = radio[1];
      _sf.text = radio[2];
      _cr.text = radio[3];
    }
    _txPower.text = _valueOf(await _cli('get tx'));
    _duty.text = _valueOf(await _cli('get dutycycle')).replaceAll('%', '');
    _cad = _valueOf(await _cli('get cad')) == 'on';
    _advertMin.text = _valueOf(await _cli('get advert.interval'));
    _floodHours.text = _valueOf(await _cli('get flood.advert.interval'));
    for (var i = 0; i < _bandNames.length; i++) {
      final parts = _valueOf(await _cli('bands ${_bandNames[i]}')).split(RegExp(r'\s+'));
      for (var j = 0; j < 7 && j + 1 < parts.length; j++) {
        _bands[i][j].text = parts[j + 1];
      }
    }
    _gps = await _cli('gps');
    try {
      _stationVer = _valueOf(await _cli('ver'));
    } catch (_) {
      _stationVer = '';
    }
    _loaded = true;
    if (mounted) setState(() {});
  }

  StationCopy _snapshot(String label) {
    String two(int n) => n.toString().padLeft(2, '0');
    final now = DateTime.now();
    final stamp = '${two(now.day)}/${two(now.month)}/${now.year} ${two(now.hour)}:${two(now.minute)}';
    return StationCopy(
      id: now.microsecondsSinceEpoch.toString(),
      label: label.trim().isEmpty ? stamp : label.trim(),
      savedAt: stamp,
      values: {
        'name': _name.text.trim(),
        'lat': _lat.text.trim(),
        'lon': _lon.text.trim(),
        'freq': _freq.text.trim(),
        'bw': _bw.text.trim(),
        'sf': _sf.text.trim(),
        'cr': _cr.text.trim(),
        'tx': _txPower.text.trim(),
        'duty': _duty.text.trim(),
        'advert': _advertMin.text.trim(),
        'flood': _floodHours.text.trim(),
      },
      bands: [
        for (final row in _bands) [for (final controller in row) controller.text.trim()],
      ],
      cad: _cad,
    );
  }

  void _fill(StationCopy copy) {
    _name.text = copy.values['name'] ?? '';
    _lat.text = copy.values['lat'] ?? '';
    _lon.text = copy.values['lon'] ?? '';
    _freq.text = copy.values['freq'] ?? '';
    _bw.text = copy.values['bw'] ?? '';
    _sf.text = copy.values['sf'] ?? '';
    _cr.text = copy.values['cr'] ?? '';
    _txPower.text = copy.values['tx'] ?? '';
    _duty.text = copy.values['duty'] ?? '';
    _advertMin.text = copy.values['advert'] ?? '';
    _floodHours.text = copy.values['flood'] ?? '';
    _cad = copy.cad;
    for (var i = 0; i < _bands.length && i < copy.bands.length; i++) {
      for (var j = 0; j < _bands[i].length && j < copy.bands[i].length; j++) {
        _bands[i][j].text = copy.bands[i][j];
      }
    }
  }

  void _accept(String reply) {
    final lower = reply.toLowerCase();
    if (lower.startsWith('err') || lower.startsWith('??')) {
      throw StateError(reply);
    }
  }

  Future<void> _pushAll() async {
    _accept(await _cli('set name ${_name.text.trim()}'));
    _accept(await _cli('set lat ${_lat.text.trim()}'));
    _accept(await _cli('set lon ${_lon.text.trim()}'));
    _accept(await _cli('set radio ${_freq.text.trim()},${_bw.text.trim()},${_sf.text.trim()},${_cr.text.trim()}'));
    _accept(await _cli('set tx ${_txPower.text.trim()}'));
    _accept(await _cli('set dutycycle ${_duty.text.trim()}'));
    _accept(await _cli('set cad ${_cad ? 'on' : 'off'}'));
    _accept(await _cli('set advert.interval ${_advertMin.text.trim()}'));
    _accept(await _cli('set flood.advert.interval ${_floodHours.text.trim()}'));
    for (var i = 0; i < _bandNames.length; i++) {
      final numbers = _bands[i].map((controller) => controller.text.trim()).join(' ');
      _accept(await _cli('bands ${_bandNames[i]} $numbers'));
    }
  }

  Future<void> _saveCopy() async {
    final copy = _snapshot(_copyName.text);
    _copies = [copy, ..._copies];
    _copyName.clear();
    await CopyStore.save(_copies);
    _note = 'Copie « ${copy.label} » gardée sur le téléphone.';
    if (mounted) setState(() {});
  }

  Future<void> _recall(StationCopy copy) async {
    _fill(copy);
    if (_write == null) {
      setState(() => _status = 'Copie « ${copy.label} » affichée. Connecte la station pour l’envoyer.');
      return;
    }
    await _run(() async {
      await _pushAll();
      await _reload();
      _note = 'Copie « ${copy.label} » rappelée sur la station. La radio s’applique après redémarrage.';
    });
  }

  Future<void> _deleteCopy(StationCopy copy) async {
    _copies = _copies.where((item) => item.id != copy.id).toList();
    await CopyStore.save(_copies);
    if (mounted) setState(() {});
  }

  Future<void> _run(Future<void> Function() action) async {
    if (_write == null || _busy) return;
    setState(() => _busy = true);
    try {
      await action();
    } catch (error) {
      _note = 'Échec : $error';
    } finally {
      if (mounted) setState(() => _busy = false);
    }
  }

  Future<void> _usePhonePosition() async {
    setState(() {
      _busy = true;
      _status = 'Lecture de la position du téléphone…';
    });
    try {
      final enabled = await Geolocator.isLocationServiceEnabled();
      if (!enabled) {
        _note = 'La localisation du téléphone est coupée.';
        _status = _note;
        return;
      }
      var permission = await Geolocator.checkPermission();
      if (permission == LocationPermission.denied) {
        permission = await Geolocator.requestPermission();
      }
      if (permission == LocationPermission.denied || permission == LocationPermission.deniedForever) {
        _note = 'Le téléphone n’autorise pas la position.';
        _status = _note;
        return;
      }
      Position? fix;
      try {
        fix = await Geolocator.getCurrentPosition(
          locationSettings: const LocationSettings(
            accuracy: LocationAccuracy.high,
            timeLimit: Duration(seconds: 15),
          ),
        );
      } catch (_) {
        fix = await Geolocator.getLastKnownPosition();
      }
      if (fix == null) {
        _note = 'Aucune position disponible sur le téléphone.';
        _status = _note;
        return;
      }
      _lat.text = fix.latitude.toStringAsFixed(6);
      _lon.text = fix.longitude.toStringAsFixed(6);
      _note = 'Position du téléphone placée. Enregistre l’identité pour l’envoyer à la station.';
      _status = 'Position du téléphone : ${_lat.text}, ${_lon.text}.';
    } catch (error) {
      _note = 'Position du téléphone indisponible : $error';
      _status = _note;
    } finally {
      if (mounted) setState(() => _busy = false);
    }
  }

  Future<void> _saveIdentity() async {
    await _run(() async {
      _note = await _cli('set name ${_name.text.trim()}');
      _note = await _cli('set lat ${_lat.text.trim()}');
      _note = await _cli('set lon ${_lon.text.trim()}');
      final password = _password.text.trim();
      if (password.isNotEmpty) _note = await _cli('password $password');
      _password.clear();
    });
  }

  Future<void> _saveRadio() async {
    await _run(() async {
      _note = await _cli('set radio ${_freq.text.trim()},${_bw.text.trim()},${_sf.text.trim()},${_cr.text.trim()}');
      _note = await _cli('set tx ${_txPower.text.trim()}');
      _note = await _cli('set dutycycle ${_duty.text.trim()}');
      _note = await _cli('set cad ${_cad ? 'on' : 'off'}');
    });
  }

  Future<void> _saveAdverts() async {
    await _run(() async {
      _note = await _cli('set advert.interval ${_advertMin.text.trim()}');
      _note = await _cli('set flood.advert.interval ${_floodHours.text.trim()}');
    });
  }

  Future<void> _saveBand(int index) async {
    await _run(() async {
      final numbers = _bands[index].map((controller) => controller.text.trim()).join(' ');
      _note = await _cli('bands ${_bandNames[index]} $numbers');
    });
  }

  Future<void> _setClock() async {
    await _run(() async {
      final seconds = DateTime.now().millisecondsSinceEpoch ~/ 1000;
      final data = ByteData(5);
      data.setUint8(0, 6);
      data.setUint32(1, seconds, Endian.little);
      final pending = _wait((frame) => frame.isNotEmpty && (frame[0] == 0 || frame[0] == 1));
      await _send(data.buffer.asUint8List());
      final frame = await pending;
      if (frame[0] != 0) throw StateError('heure plus ancienne refusée');
      await _reload();
      _note = 'Heure du téléphone envoyée.';
    });
  }

  Widget _field(String label, TextEditingController controller, {String? hint, bool mono = false}) {
    return Padding(
      padding: const EdgeInsets.only(bottom: 8),
      child: TextField(
        controller: controller,
        style: TextStyle(fontSize: 14, fontFamily: mono ? 'monospace' : null, color: _ink),
        decoration: InputDecoration(labelText: label, helperText: hint, helperMaxLines: 2),
      ),
    );
  }

  Widget _section(String title, List<Widget> children) {
    return Container(
      margin: const EdgeInsets.only(bottom: 10),
      padding: const EdgeInsets.fromLTRB(12, 10, 12, 8),
      decoration: BoxDecoration(color: _panel, border: Border.all(color: _line), borderRadius: BorderRadius.circular(2)),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Text(title, style: const TextStyle(fontSize: 11, letterSpacing: 1.2, fontWeight: FontWeight.w600, color: _muted)),
          const SizedBox(height: 10),
          ...children,
        ],
      ),
    );
  }

  Widget _pair(Widget left, Widget right) {
    return Row(
      crossAxisAlignment: CrossAxisAlignment.start,
      children: [
        Expanded(child: left),
        const SizedBox(width: 8),
        Expanded(child: right),
      ],
    );
  }

  @override
  Widget build(BuildContext context) {
    final connected = _write != null;
    return Scaffold(
      appBar: AppBar(
        toolbarHeight: 64,
        title: Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          mainAxisAlignment: MainAxisAlignment.center,
          children: [
            const Text('MC-Conf MTO', style: TextStyle(fontSize: 16, fontWeight: FontWeight.w600, letterSpacing: 0.2, height: 1.1)),
            Text(_appVersion, style: const TextStyle(fontSize: 11, fontWeight: FontWeight.w500, color: _muted, height: 1.2)),
          ],
        ),
        actions: [
          if (connected)
            IconButton(
              tooltip: 'Relire',
              onPressed: _busy ? null : () => _run(_reload),
              icon: const Icon(Icons.refresh, size: 20),
            ),
          if (connected)
            IconButton(
              tooltip: 'Déconnecter',
              onPressed: _disconnect,
              icon: const Icon(Icons.link_off, size: 20),
            ),
        ],
        bottom: PreferredSize(
          preferredSize: const Size.fromHeight(2),
          child: _busy ? const LinearProgressIndicator(minHeight: 2, color: Color(0xFF1C3D4E)) : const SizedBox(height: 2),
        ),
      ),
      body: ListView(
        padding: const EdgeInsets.fromLTRB(12, 8, 12, 24),
        children: [
          Text(_status, style: const TextStyle(fontSize: 13, height: 1.35, color: _muted)),
          const SizedBox(height: 10),
          if (!connected) ...[
            Align(
              alignment: Alignment.centerLeft,
              child: FilledButton(onPressed: _busy ? null : _scan, child: const Text('Chercher')),
            ),
            for (final result in _seen.values)
              InkWell(
                onTap: _busy ? null : () => _connect(result.device, _deviceLabel(result)),
                child: Container(
                  margin: const EdgeInsets.only(top: 8),
                  padding: const EdgeInsets.symmetric(horizontal: 12, vertical: 10),
                  decoration: BoxDecoration(color: _panel, border: Border.all(color: _line)),
                  child: Row(
                    children: [
                      Expanded(
                        child: Column(
                          crossAxisAlignment: CrossAxisAlignment.start,
                          children: [
                            Text(_deviceLabel(result), style: const TextStyle(fontWeight: FontWeight.w600, color: _ink)),
                            const SizedBox(height: 2),
                            Text(result.device.remoteId.str, style: const TextStyle(fontFamily: 'monospace', fontSize: 12, color: _muted)),
                          ],
                        ),
                      ),
                      const Icon(Icons.chevron_right, size: 18, color: _muted),
                    ],
                  ),
                ),
              ),
          ],
          if (connected) ...[
            Container(
              width: double.infinity,
              padding: const EdgeInsets.symmetric(horizontal: 12, vertical: 10),
              decoration: BoxDecoration(color: _panel, border: Border.all(color: _line)),
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: [
                  Text(_peer, style: const TextStyle(fontFamily: 'monospace', fontSize: 13, height: 1.4, fontWeight: FontWeight.w600, color: _ink)),
                  if (_stationVer.isNotEmpty) ...[
                    const SizedBox(height: 4),
                    Text(_stationVer, style: const TextStyle(fontFamily: 'monospace', fontSize: 12, height: 1.3, color: _muted)),
                  ],
                ],
              ),
            ),
            const SizedBox(height: 12),
            if (_face.isNotEmpty)
              _section('Écran', [
                Text(
                  _face == 'large'
                      ? 'Grand : valeurs en gros, flèche après chaque mesure, sans la courbe.'
                      : 'Complet : tableau détaillé et courbe des dernières heures.',
                  style: const TextStyle(fontSize: 13, height: 1.35, color: _ink),
                ),
                const SizedBox(height: 8),
                Wrap(
                  spacing: 8,
                  children: [
                    _face == 'large'
                        ? const FilledButton(onPressed: null, child: Text('Grand'))
                        : OutlinedButton(onPressed: _busy ? null : () => _run(() => _setFace('large')), child: const Text('Grand')),
                    _face == 'complet'
                        ? const FilledButton(onPressed: null, child: Text('Complet'))
                        : OutlinedButton(onPressed: _busy ? null : () => _run(() => _setFace('complet')), child: const Text('Complet')),
                  ],
                ),
              ]),
            if (_face.isEmpty) ...[
            _section('Horloge', [
              Text(_clock, style: const TextStyle(fontFamily: 'monospace', fontSize: 18, fontWeight: FontWeight.w600, color: _ink)),
              Align(alignment: Alignment.centerLeft, child: TextButton(onPressed: _busy ? null : _setClock, child: const Text('Heure du téléphone'))),
            ]),
            _section('Station', [
              Text(_gps, style: const TextStyle(fontFamily: 'monospace', fontSize: 12, height: 1.4, color: _ink)),
              const SizedBox(height: 8),
              _field('Nom', _name),
              _pair(_field('Latitude', _lat, mono: true), _field('Longitude', _lon, mono: true)),
              Align(alignment: Alignment.centerLeft, child: TextButton(onPressed: _busy ? null : _usePhonePosition, child: const Text('Position du téléphone'))),
              _field('Mot de passe', _password, hint: 'Vide : inchangé'),
              Align(alignment: Alignment.centerRight, child: FilledButton(onPressed: _busy ? null : _saveIdentity, child: const Text('Enregistrer'))),
            ]),
            _section('Radio', [
              _pair(_field('Fréquence MHz', _freq, mono: true), _field('Bande kHz', _bw, mono: true)),
              _pair(_field('SF', _sf, mono: true), _field('CR', _cr, mono: true)),
              _pair(_field('Puissance dBm', _txPower, mono: true), _field('Duty cycle %', _duty, mono: true)),
              Row(
                children: [
                  const Expanded(child: Text('CAD avant émission', style: TextStyle(fontSize: 13, color: _ink))),
                  Switch(value: _cad, onChanged: _busy ? null : (value) => setState(() => _cad = value)),
                ],
              ),
              Align(alignment: Alignment.centerRight, child: FilledButton(onPressed: _busy ? null : _saveRadio, child: const Text('Enregistrer'))),
            ]),
            _section('Annonces', [
              _pair(
                _field('Locale, min', _advertMin, mono: true, hint: '0 ou 3–240'),
                _field('Flood, h', _floodHours, mono: true, hint: '0 ou 3–168'),
              ),
              Align(alignment: Alignment.centerRight, child: FilledButton(onPressed: _busy ? null : _saveAdverts, child: const Text('Enregistrer'))),
              Wrap(
                spacing: 8,
                children: [
                  OutlinedButton(onPressed: _busy ? null : () => _run(() async => _note = await _cli('advert.zerohop')), child: const Text('Locale')),
                  OutlinedButton(onPressed: _busy ? null : () => _run(() async => _note = await _cli('advert')), child: const Text('Flood')),
                  OutlinedButton(onPressed: _busy ? null : () => _run(() async => _note = await _cli('tx')), child: const Text('Mesure')),
                ],
              ),
            ]),
            _section('Copies', [
              _field('Nom', _copyName, hint: 'Vide : date et heure'),
              Align(alignment: Alignment.centerRight, child: FilledButton(onPressed: _busy || !_loaded ? null : _saveCopy, child: const Text('Sauver'))),
              for (final copy in _copies)
                Padding(
                  padding: const EdgeInsets.only(bottom: 6),
                  child: Row(
                    children: [
                      Expanded(
                        child: Column(
                          crossAxisAlignment: CrossAxisAlignment.start,
                          children: [
                            Text(copy.label, style: const TextStyle(fontWeight: FontWeight.w600, color: _ink)),
                            Text(copy.savedAt, style: const TextStyle(fontSize: 12, color: _muted)),
                          ],
                        ),
                      ),
                      TextButton(onPressed: _busy ? null : () => _recall(copy), child: const Text('Rappeler')),
                      IconButton(onPressed: _busy ? null : () => _deleteCopy(copy), icon: const Icon(Icons.close, size: 18), tooltip: 'Supprimer'),
                    ],
                  ),
                ),
            ]),
            _section('Bandes', [
              const Text('moy, low, high, veryLow, warnLow, warnHigh, veryHigh', style: TextStyle(fontSize: 12, color: _muted)),
              const SizedBox(height: 8),
              for (var i = 0; i < _bandNames.length; i++) ...[
                Text(_bandLabels[i], style: const TextStyle(fontSize: 13, fontWeight: FontWeight.w600, color: _ink)),
                const SizedBox(height: 6),
                Wrap(
                  spacing: 6,
                  runSpacing: 0,
                  children: [
                    for (var j = 0; j < 7; j++) SizedBox(width: 92, child: _field(_bandHints[j], _bands[i][j], mono: true)),
                  ],
                ),
                Align(
                  alignment: Alignment.centerRight,
                  child: TextButton(onPressed: _busy ? null : () => _saveBand(i), child: const Text('Enregistrer')),
                ),
              ],
            ]),
            ],
            if (_note.isNotEmpty)
              Container(
                width: double.infinity,
                padding: const EdgeInsets.all(10),
                decoration: BoxDecoration(border: Border.all(color: _line)),
                child: SelectableText(_note, style: const TextStyle(fontFamily: 'monospace', fontSize: 12, height: 1.4, color: _ink)),
              ),
          ],
        ],
      ),
    );
  }
}
