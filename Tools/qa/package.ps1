# QA용 Shipping 빌드를 만들고 zip으로 묶음. 결과는 git에 넣지 않는 Releases에 둠
param([string]$Name = 'QA-20261231-3', [switch]$ZipOnly)
$Root = (Resolve-Path "$PSScriptRoot\..\..").Path
$Engine = 'D:\Epic Games\UE_5.9'
$Build = "$Root\Releases\QA\Windows"
$Zip = "$Root\Releases\Minidelier-$Name.zip"

if ((Get-Content "$PSScriptRoot\README.txt" -Encoding UTF8 -TotalCount 1) -notlike "*$Name") { throw 'README 첫 줄의 빌드 이름이 다름' }
if (Test-Path $Zip) { throw "이미 있는 파일: $Zip" }

if (-not $ZipOnly) {
	& "$Engine\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun "-project=$Root\Minidelier.uproject" -noP4 -platform=Win64 -clientconfig=Shipping -build -cook -stage -pak -iostore -compressed -prereqs -nodebuginfo -archive "-archivedirectory=$Root\Releases\QA" -utf8output -unattended
	if ($LASTEXITCODE -ne 0) { throw '패키징 실패' }
}

Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
$Archive = [System.IO.Compression.ZipFile]::Open($Zip, 'Create')
try {
	$Files = Get-ChildItem $Build -Recurse -File | Where-Object { $_.Name -notlike 'Manifest_*.txt' } | ForEach-Object { @{ Path = $_.FullName; Name = $_.FullName.Substring($Build.Length + 1) } }
	$Files += @{ Path = "$PSScriptRoot\README.txt"; Name = 'README.txt' }
	$Files += @{ Path = "$Root\Docs\qa-feedback.md"; Name = 'qa-feedback.md' }
	foreach ($File in $Files) {
		[void][System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($Archive, $File.Path, "Minidelier-$Name/" + $File.Name.Replace('\', '/'))
	}
}
finally { $Archive.Dispose() }
Get-Item $Zip | Select-Object FullName, Length
