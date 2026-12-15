param(
    [string]$Text = '今天下午三点，我们在会议室讨论一下本地语音识别的测试结果。',
    [string]$OutputPath = "$(Split-Path $PSScriptRoot)\test.pcm"
)
$ErrorActionPreference = 'Stop'
$voice = New-Object -ComObject SAPI.SpVoice
$voices = $voice.GetVoices('Language=804')
if (!$voices.Count) { throw 'Install a Chinese Windows SAPI voice to generate this test.' }
$voice.Voice = $voices.Item(0)
$stream = New-Object -ComObject SAPI.SpMemoryStream
$format = New-Object -ComObject SAPI.SpAudioFormat
$format.Type = 18
$stream.Format = $format
$voice.AudioOutputStream = $stream
[void]$voice.Speak($Text)
[IO.File]::WriteAllBytes($OutputPath, $stream.GetData())
