; MSN020 Cleanup — Windows インストーラー（Inno Setup 6）
; GitHub Actions から:  iscc /DMyAppVersion=<ver> packaging\win\MSN020-Cleanup.iss
; AppId は製品ごとに固定。更新で変えない
#define MyAppName "MSN020 Cleanup"
#define BaseName "MSN020-Cleanup"
#define Target "CleanupLab"
#define AppGuid "{{5B7A695A-B520-4466-803A-434331652822}"
#define SupportURL "https://github.com/kazufumi01/CleanupLab/issues"
#include "common.iss"
