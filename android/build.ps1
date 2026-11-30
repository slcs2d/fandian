param([Parameter(Mandatory)][string]$Tools,[Parameter(Mandatory)][string]$AndroidJar,[Parameter(Mandatory)][string]$Stage,[Parameter(Mandatory)][string]$KeyStore,[Parameter(Mandatory)][string]$Apk)
$ErrorActionPreference='Stop'; $src=$PSScriptRoot
function Check { if($LASTEXITCODE -ne 0){throw "构建失败：退出码 $LASTEXITCODE"} }
$null=New-Item -ItemType Directory -Force $Stage,"$Stage/gen","$Stage/classes","$Stage/dex"
& "$Tools/aapt2.exe" compile --dir "$src/res" -o "$Stage/res.zip"; Check
& "$Tools/aapt2.exe" link -o "$Stage/unsigned.apk" -I $AndroidJar --manifest "$src/AndroidManifest.xml" -A "$src/assets" --java "$Stage/gen" "$Stage/res.zip"; Check
& javac -encoding UTF-8 --release 8 -classpath $AndroidJar -d "$Stage/classes" "$src/src/cn/fandian/mobile/Main.java" "$Stage/gen/cn/fandian/mobile/R.java"; Check
& "$env:JAVA_HOME/bin/jar.exe" cf "$Stage/app.jar" -C "$Stage/classes" .; Check
& java -cp "$Tools/lib/d8.jar" com.android.tools.r8.D8 --min-api 24 --lib $AndroidJar --output "$Stage/dex" "$Stage/app.jar"; Check
& "$env:JAVA_HOME/bin/jar.exe" uf "$Stage/unsigned.apk" -C "$Stage/dex" classes.dex; Check
& "$Tools/zipalign.exe" -f 4 "$Stage/unsigned.apk" "$Stage/aligned.apk"; Check
& java -jar "$Tools/lib/apksigner.jar" sign --ks $KeyStore --ks-key-alias fandian --ks-pass env:FD_KS_PASS --v4-signing-enabled false --out $Apk "$Stage/aligned.apk"; Check
& java -jar "$Tools/lib/apksigner.jar" verify --verbose --print-certs $Apk; Check
