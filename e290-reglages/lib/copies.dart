import 'dart:convert';

import 'package:shared_preferences/shared_preferences.dart';

class CompanionCopy {
  CompanionCopy({
    required this.id,
    required this.label,
    required this.savedAt,
    required this.values,
    required this.face,
    required this.cad,
  });

  final String id;
  final String label;
  final String savedAt;
  final Map<String, String> values;
  final String face;
  final bool cad;

  Map<String, Object> toJson() => {
        'id': id,
        'label': label,
        'savedAt': savedAt,
        'values': values,
        'face': face,
        'cad': cad,
      };

  factory CompanionCopy.fromJson(Map<String, dynamic> json) {
    final values = (json['values'] as Map).map((key, value) => MapEntry(key.toString(), value.toString()));
    final face = json['face'] == 'complet' ? 'complet' : 'simple';
    return CompanionCopy(
      id: json['id'].toString(),
      label: json['label'].toString(),
      savedAt: json['savedAt'].toString(),
      values: values,
      face: face,
      cad: json['cad'] == true,
    );
  }
}

class CopyStore {
  static const _key = 'mc_conf_e290_copies';

  static Future<List<CompanionCopy>> load() async {
    final prefs = await SharedPreferences.getInstance();
    final raw = prefs.getString(_key);
    if (raw == null || raw.isEmpty) return [];
    final list = jsonDecode(raw) as List;
    return list.map((item) => CompanionCopy.fromJson(item as Map<String, dynamic>)).toList();
  }

  static Future<void> save(List<CompanionCopy> copies) async {
    final prefs = await SharedPreferences.getInstance();
    await prefs.setString(_key, jsonEncode(copies.map((copy) => copy.toJson()).toList()));
  }
}
