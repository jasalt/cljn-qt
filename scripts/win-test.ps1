param([string[]]$Tests)
$env:QT_QPA_PLATFORM='offscreen'
$env:PATH='C:\msys64\clang64\bin;'+$env:PATH
foreach ($t in $Tests) {
  $o = "C:\msys64\home\Docker\o-$t.txt"; $e = "C:\msys64\home\Docker\e-$t.txt"
  $p = Start-Process -FilePath "C:\msys64\home\Docker\cljn-qt\target\$t.exe" -WorkingDirectory "C:\msys64\home\Docker\cljn-qt" -PassThru -WindowStyle Hidden -RedirectStandardOutput $o -RedirectStandardError $e
  if (-not $p.WaitForExit(45000)) { Stop-Process -Id $p.Id -Force; $rc = 'TIMEOUT' } else { $rc = $p.ExitCode }
  $all = ((Get-Content $o -Raw) + (Get-Content $e -Raw)) -split "`n" | Where-Object { $_ -and $_ -notmatch 'propagateSizeHints' }
  "$t rc=$rc | " + (($all | Select-Object -First 1) -replace '\s+',' ') + ' || ' + (($all | Select-Object -Last 1) -replace '\s+',' ')
}
