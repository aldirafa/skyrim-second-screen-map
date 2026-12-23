# skyrim-second-screen-map

Mod Skyrim yang menampilkan map live dengan posisi player di monitor kedua.

Target: Skyrim Anniversary Edition 1.6.1179 (GOG), SKSE64 2.2.6.

## Status

- [x] Tahap 1: plugin SKSE minimal
- [x] Tahap 2: baca posisi, arah, dan worldspace player
- [x] Tahap 3: aplikasi map di monitor kedua
- [x] Tahap 4: sambungkan lewat shared memory
- [ ] Tahap 5: kalibrasi, interior, Solstheim (tinggal tes Solstheim)
- [ ] Tahap 6: marker lokasi, quest, dan marker buatan pemain

## Build

Butuh Visual Studio dengan workload *Desktop development with C++* (termasuk
CMake dan vcpkg) dan Git.

Buka **x64 Native Tools Command Prompt for VS**, lalu:

```bat
git clone --recurse-submodules https://github.com/aldirafa/skyrim-second-screen-map.git
cd skyrim-second-screen-map
cmake --preset release
cmake --build --preset install
```

Hasilnya ada di `dist/SKSE/Plugins/`: `SecondScreenMap.dll` (plugin) dan
`SecondScreenMap/SecondScreenMapApp.exe` (aplikasi map).

## Aplikasi map

Plugin membuka aplikasi ini otomatis kalau ada monitor kedua, dan aplikasinya
menutup sendiri waktu game berakhir. Kalau dibuka manual, yang tampil adalah rute
demo di monitor kedua. Tutup dengan Esc setelah window-nya
diklik. `--window` membuka window biasa, dan `--snapshot file.png` menyimpan satu
frame ke gambar.

Map dirakit dari tekstur medan jarak jauh (LOD) milik game, jadi tidak ada gambar
yang perlu disiapkan. Untuk memakai gambar sendiri, lihat `maps/maps.ini`.

`--export-map Tamriel map.png` menyimpan seluruh map ke gambar, beserta laporan
`map.txt`. Kalau `.exe` tidak berada di folder `Data` Skyrim, tambahkan
`--data "<folder Data>"`.

## Pasang

Salin folder `dist/SKSE` ke folder `Data` Skyrim, atau jadikan isi `dist`
sebagai mod di mod manager. Butuh SKSE64 dan Address Library for SKSE Plugins.

Log: `Documents/My Games/Skyrim Special Edition GOG/SKSE/SecondScreenMap.log`

## Struktur

| Path | Isi |
|---|---|
| `plugin/` | Plugin SKSE (DLL yang dimuat game) |
| `app/` | Aplikasi map di monitor kedua (Win32 + Direct2D) |
| `shared/` | Format data yang dibagi plugin dan aplikasi |
| `tests/` | Game palsu untuk mengetes sambungannya tanpa Skyrim |
| `extern/bcdec` | Pembaca tekstur BC1-BC7 ([bcdec](https://github.com/iOrange/bcdec), MIT/Unlicense) |
| `extern/CommonLibSSE-NG` | Library untuk mengakses engine Skyrim (submodule, v22.3.0, GPL-3.0) |
