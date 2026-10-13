# UEFI:NTFS

`uefi-ntfs.img` — образ маленького FAT-раздела с загрузчиком
[UEFI:NTFS](https://github.com/pbatard/uefi-ntfs) (автор Pete Batard) и
драйверами NTFS/exFAT для прошивок UEFI без поддержки NTFS.

Используется по той же схеме, что в Rufus: на носителе создаются два раздела —
большой NTFS с содержимым образа и маленький FAT с этим загрузчиком. Прошивка
грузит `EFI/Boot/bootx64.efi` с FAT, загрузчик подгружает драйвер
`EFI/Rufus/ntfs_x64.efi`, находит NTFS-раздел на том же носителе и передаёт
управление `\efi\boot\bootx64.efi` уже с него. Это снимает ограничение FAT32 в
4 ГиБ на файл и позволяет писать образы Windows с `install.wim` больше 4 ГиБ.

Файл взят из проекта Rufus: `res/uefi/uefi-ntfs.img`, без изменений.

- Источник: <https://github.com/pbatard/rufus/tree/master/res/uefi>
- SHA-256: `72683fa1250eeea772d3399277b434d4e55ba8dd0dc926e52d817e701fc2eb9e`
- Лицензия: GNU GPL v3 (совместима с лицензией проекта, GPL-3.0-or-later).
  Драйвер NTFS происходит из ntfs-3g, драйвер exFAT — из EfiFs.
