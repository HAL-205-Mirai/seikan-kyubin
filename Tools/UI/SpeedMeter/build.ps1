$ErrorActionPreference = 'Stop'
Get-ChildItem -Path $PSScriptRoot -Filter '*.svg' | ForEach-Object {
	$png = [System.IO.Path]::ChangeExtension($_.FullName, '.png')
	magick -background none $_.FullName "PNG32:$png"
	if ($LASTEXITCODE -ne 0) { throw "magick failed for $($_.Name)" }
}
