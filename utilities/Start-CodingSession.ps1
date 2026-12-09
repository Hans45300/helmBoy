Write-Host 'Starting coding session...' -ForegroundColor Cyan

# Se place automatiquement a la racine du depot Git
$repoRoot = & git -C $PSScriptRoot rev-parse --show-toplevel
Set-Location $repoRoot

# 1. Mise a jour du depot principal
Write-Host "`n[1/2] Updating Main Repository..." -ForegroundColor Yellow
& git fetch
& git pull

# 2. Verification et mise a jour detaillee de chaque sous-module
Write-Host "`n[2/2] Checking & Updating Submodules..." -ForegroundColor Yellow

# Le [1] permet de ne recuperer que le chemin (la deuxieme colonne)
$submodules = & git config --file .gitmodules --get-regexp path | ForEach-Object { ($_ -split ' ')[1] }

if (-not $submodules) {
    Write-Host '  Aucun sous-module trouve.' -ForegroundColor DarkGray
}
else {
    foreach ($sub in $submodules) {
        Write-Host "  -> $sub : " -NoNewline

        $before = $null
        if (Test-Path "$sub/.git") {
            $before = & git -C $sub rev-parse HEAD 2>$null
        }

        $output = & git submodule update --init --recursive $sub 2>&1
        $exitCode = $LASTEXITCODE

        if ($exitCode -ne 0) {
            Write-Host 'ERREUR' -ForegroundColor Red
            Write-Host "     $output" -ForegroundColor DarkRed
        }
        else {
            $after = & git -C $sub rev-parse HEAD 2>$null
            $shortHash = $after.Substring(0, 7)

            if (-not $before) {
                Write-Host "Initialise ($shortHash)" -ForegroundColor Green
            }
            elseif ($before -ne $after) {
                Write-Host "Mis a jour ($($before.Substring(0, 7)) -> $shortHash)" -ForegroundColor Green
            }
            else {
                Write-Host "Deja a jour ($shortHash)" -ForegroundColor DarkGray
            }
        }
    }
}

Write-Host "`nDone!" -ForegroundColor Cyan
