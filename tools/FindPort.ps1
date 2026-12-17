$ErrorActionPreference='Stop'
function Get-UsbSnapshot {
  Get-PnpDevice -PresentOnly | Where-Object { $_.InstanceId -match '^(USB|FTDIBUS)\\' }
}
Write-Host 'Disconnect only the ESP32-CAM-MB USB cable.'
Read-Host 'Press Enter while unplugged' | Out-Null
$before=@(Get-UsbSnapshot | ForEach-Object InstanceId)
Write-Host 'Plug the programmer directly into the laptop now. Watching for 60 seconds...'
$deadline=(Get-Date).AddSeconds(60)
$seen=@()
do {
  $new=@(Get-UsbSnapshot | Where-Object { $_.InstanceId -notin $before })
  foreach ($dev in $new) {
    if ($dev.Status -eq 'OK' -and $dev.Class -eq 'Ports' -and $dev.FriendlyName -match '\((COM\d+)\)') {
      Write-Host "New USB port: $($Matches[1]) - $($dev.FriendlyName)" -ForegroundColor Green
      Write-Host 'Select this port in Arduino if the programmer was the only device connected.'
      exit 0
    }
    if ($dev.InstanceId -notin $seen) {
      $seen+=$dev.InstanceId
      Write-Host "USB detected: $($dev.FriendlyName) $(($dev.InstanceId -split '\\')[1])  $($dev.Status)"
    }
  }
  Start-Sleep -Milliseconds 800
} while ((Get-Date) -lt $deadline)
if ($seen.Count) { Write-Host 'USB activity detected but no working COM port. Check the device ID and driver.' }
else { Write-Host 'No new USB device. Try another known data cable and USB socket.' }
