
param (
    [ValidateSet('helmboy_Public', 'hans45300')]
    [string]$targetRepo = 'hans45300'
)

if ($targetRepo -eq 'helmboy_Public') {
    $destinationPath = $psscriptRoot + "\..\..\HelmBoy_Public\"
} else {
    $destinationPath = $psscriptRoot + "\..\..\hans45300 (public)\helmBoy\"
}
$sourcePath = $psscriptRoot + "\..\"
write-host "Copying files from $sourcePath to $destinationPath"
if (Test-Path $destinationPath) {

    Write-Host "Cleaning existing HelmBoyPublic directory..."
    remove-item -Path "$destinationPath/concurrentqueue" -Recurse -Force
    remove-item -Path "$destinationPath/docs" -Recurse -Force
    remove-item -Path "$destinationPath/externals" -Recurse -Force
    remove-item -Path "$destinationPath/fonts" -Recurse -Force
    remove-item -Path "$destinationPath/images" -Recurse -Force
    remove-item -Path "$destinationPath/mopo" -Recurse -Force
    remove-item -Path "$destinationPath/patches" -Recurse -Force
    remove-item -Path "$destinationPath/src" -Recurse -Force
    remove-item -Path "$destinationPath/utilities" -Recurse -Force
    Get-childitem -Path $destinationPath -file | Remove-Item -Force

<#
    Write-Host "Creating new HelmBoyPublic directory structure..."
    new-item -path "$destinationPath/binaries" -itemtype directory
    new-item -path "$destinationPath/concurrentqueue" -itemtype directory
    new-item -path "$destinationPath/docs" -itemtype directory
    new-item -path "$destinationPath/externals" -itemtype directory
    new-item -path "$destinationPath/fonts" -itemtype directory
    new-item -path "$destinationPath/images" -itemtype directory
    new-item -path "$destinationPath/mopo" -itemtype directory
    new-item -path "$destinationPath/patches" -itemtype directory
    new-item -path "$destinationPath/src" -itemtype directory
#>
    new-item -path "$destinationPath/utilities" -itemtype directory

#    Copy-Item -Path "$sourcePath/Generated Binaries" -Destination "$destinationPath/binaries"
#    get-childitem -Path "$sourcePath/installer" | sort-object CreationTime | select-object -last 1 | Copy-Item -Destination "$destinationPath/binaries"
    write-host "Copying files to HelmBoyPublic  directory..."
    Copy-item -Path "$sourcepath/concurrentqueue" -Destination "$destinationPath" -Recurse
    write-host "Copying files to HelmBoyPublic docs directory..."
    Copy-Item -Path "$sourcePath/docs" -Destination "$destinationPath" -Recurse
    write-host "Copying files to HelmBoyPublic externals ASIOSDK directory..."
    Copy-Item -Path "$sourcePath/externals/ASIOSDK" -Destination "$destinationPath/externals/ASIOSDK" -Recurse
    write-host "Copying files to HelmBoyPublic fonts directory..."
    Copy-Item -Path "$sourcePath/fonts" -Destination "$destinationPath" -Recurse
    write-host "Copying files to HelmBoyPublic images directory..."
    Copy-Item -Path "$sourcePath/images" -Destination "$destinationPath" -Recurse
    write-host "Copying files to HelmBoyPublic mopo directory..."
    Copy-Item -Path "$sourcePath/mopo" -Destination "$destinationPath" -Recurse
    write-host "Copying files to HelmBoyPublic patches directory..."
    Copy-Item -Path "$sourcePath/patches" -Destination "$destinationPath" -Recurse
    write-host "Copying files to HelmBoyPublic src directory..."
    Copy-Item -Path "$sourcePath/src" -Destination "$destinationPath" -Recurse
    write-host "Copying files to HelmBoyPublic utilities BuildAndCompile scripts..."
    Copy-Item -Path "$sourcePath/utilities/BuildAndCompile.*" -Destination "$destinationPath/utilities" -Recurse
    write-host "Copying files to HelmBoyPublic Start-CodingSession.* scripts..."
    Copy-Item -Path "$sourcePath/utilities/Start-CodingSession.*" -Destination "$destinationPath/utilities" -Recurse
    write-host "Copying files to HelmBoyPublic root directory content..."
    get-childitem -Path "$sourcepath" -File | Copy-Item -Destination "$destinationPath"
} else {
    write-host "$destinationPath not found."
}
