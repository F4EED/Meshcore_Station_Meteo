import 'dart:convert';

import 'package:shared_preferences/shared_preferences.dart';

class StationCopy {
  StationCopy({
    required this.id,
    required this.label,
    required this.savedAt,
    required this.values,
    required this.bands,
    required this.cad,
  });

  final String id;
  final String label;
  final String savedAt;
  final Map<String, String> values;
  final List<List<String>> bands;
  final bool cad;

  Map<String, Object> toJson() => {
        'id': id,
        'label': label,
        'savedAt': savedAt,
        'values': values,
        'bands': bands,
        'cad': cad,
      };

  factory StationCopy.fromJson(Map<String, dynamic> json) {
    final values = (json['values'] as Map).map((key, value) => MapEntry(key.toString(), value.toString()));
    final bands = (json['bands'] as List)
        .map((row) => (row as List).map((value) => value.toString()).toList())
        .toList();
    return StationCopy(
      id: json['id'].toString(),
      label: json['label'].toString(),
      savedAt: json['savedAt'].toString(),
      values: values,
      bands: bands,
      cad: json['cad'] == true,
    );
  }
}

class CopyStore {
  static const _key = 'mc_conf_mto_copies';

  static Future<List<StationCopy>> load() async {
    final prefs = await SharedPreferences.getInstance();
    final raw = prefs.getString(_key);
    if (raw == null || raw.isEmpty) return [];
    final list = jsonDecode(raw) as List;
    return list.map((item) => StationCopy.fromJson(item as Map<String, dynamic>)).toList();
  }

  static Future<void> save(List<StationCopy> copies) async {
    final prefs = await SharedPreferences.getInstance();
    await prefs.setString(_key, jsonEncode(copies.map((copy) => copy.toJson()).toList()));
  }
}
