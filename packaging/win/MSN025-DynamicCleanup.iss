; MSN025 Dynamic Cleanup — Windows インストーラー（Inno Setup 6）
; GitHub Actions から:  iscc /DMyAppVersion=<ver> packaging\win\MSN025-DynamicCleanup.iss
; AppId は製品ごとに固定。更新で変えない
#define MyAppName "MSN025 Dynamic Cleanup"
#define BaseName "MSN025-DynamicCleanup"
#define Target "DynamicCleanupLab"
#define AppGuid "{{F80F9003-8881-4558-B759-0F442BBD8CA6}"
#define SupportURL "https://github.com/kazufumi01/CleanupLab/issues"
#include "common.iss"
