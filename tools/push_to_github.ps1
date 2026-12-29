param(
    [string]$Token = $env:GH_TOKEN,
    [string]$RepoName = 'laoba_vs_firecracker',
    [string]$Description = '老八决战裤衩 Windows 修复版：比分 + 键位设置 + 无控制台窗口（SFML + Box2D）',
    [switch]$Private
)

# 通过 GitHub REST API（api.github.com）创建仓库并一次性提交全部文件。
# 本机无法直连 github.com，所以不能用 git push / gh，只能走 API + Git Data API。

$ErrorActionPreference = 'Stop'
if ([string]::IsNullOrWhiteSpace($Token)) { throw '缺少 token：请设置环境变量 GH_TOKEN 或传 -Token' }

$root = Split-Path -Parent $PSScriptRoot
$api = 'https://api.github.com'
$headers = @{
    Authorization          = "Bearer $Token"
    Accept                 = 'application/vnd.github+json'
    'X-GitHub-Api-Version' = '2022-11-28'
    'User-Agent'           = 'laoba-uploader'
}

function Call-GH {
    param([string]$Method, [string]$Path, $Body)
    $params = @{
        Uri     = "$api$Path"
        Method  = $Method
        Headers = $headers
    }
    if ($null -ne $Body) {
        $json = $Body | ConvertTo-Json -Depth 20 -Compress
        $params.Body = [Text.Encoding]::UTF8.GetBytes($json)
        $params.ContentType = 'application/json; charset=utf-8'
    }
    if ($Method -in @('GET', 'HEAD', 'DELETE')) { $params.UseBasicParsing = $true }
    Invoke-RestMethod @params
}

Write-Host '1/6 校验 token…'
$me = Call-GH GET '/user'
Write-Host "   已登录：$($me.login)"

Write-Host '2/6 创建 / 复用仓库…'
$repo = $null
try { $repo = Call-GH GET "/repos/$($me.login)/$RepoName" } catch { $repo = $null }
if ($repo) {
    Write-Host "   仓库已存在，复用：$($repo.full_name)"
} else {
    $body = @{
        name        = $RepoName
        description = $Description
        private     = [bool]$Private
        has_issues  = $true
        has_wiki    = $false
        has_projects = $false
        auto_init   = $false
    }
    $repo = Call-GH POST '/user/repos' $body
    Write-Host "   已创建：$($repo.full_name)"
}

Write-Host '3/6 初始化仓库首个提交（空仓库无法直接调用 Git Data API）…'
$parentShas = @()
$hasMain = $false
try { $ref = Call-GH GET "/repos/$($me.login)/$RepoName/git/ref/heads/main"; $hasMain = $true } catch { $hasMain = $false }

if (-not $hasMain) {
    $readmePath = Join-Path $root 'README.md'
    $readmeB64 = [Convert]::ToBase64String([IO.File]::ReadAllBytes($readmePath))
    $init = Call-GH PUT "/repos/$($me.login)/$RepoName/contents/README.md" @{
        message = 'init: README'
        content = $readmeB64
        branch  = 'main'
    }
    $parentShas += $init.commit.sha
    Write-Host '   已建立 main 分支'
} else {
    $parentShas += $ref.object.sha
    Write-Host '   main 已存在，追加提交'
}

Write-Host '4/6 上传文件（blob）…'
$skipDirs = @('dist', 'build', 'docs\build')
$files = Get-ChildItem -LiteralPath $root -Recurse -File | Where-Object {
    $rel = $_.FullName.Substring($root.Length + 1)
    $rel -notmatch '^\.git\\' -and
    $rel -notmatch '\\\.git\\' -and
    $rel -notmatch '^dist\\' -and
    $rel -notmatch '^build\\' -and
    $_.Extension -notin @('.exe', '.o', '.obj', '.a') -and
    $_.Name -ne 'settings.cfg'
}

$tree = @()
foreach ($f in $files) {
    $rel = $f.FullName.Substring($root.Length + 1) -replace '\\', '/'
    $b64 = [Convert]::ToBase64String([IO.File]::ReadAllBytes($f.FullName))
    $blob = Call-GH POST "/repos/$($me.login)/$RepoName/git/blobs" @{ content = $b64; encoding = 'base64' }
    $tree += @{ path = $rel; mode = '100644'; type = 'blob'; sha = $blob.sha }
    Write-Host "   + $rel ($([math]::Round($f.Length / 1KB, 1)) KB)"
}

Write-Host '5/6 建立目录树与提交…'
$treeRes = Call-GH POST "/repos/$($me.login)/$RepoName/git/trees" @{ tree = $tree }
$commitRes = Call-GH POST "/repos/$($me.login)/$RepoName/git/commits" @{
    message = '老八决战裤衩 Windows 版 v2：修复黑框、加入比分与键位设置'
    tree    = $treeRes.sha
    parents = $parentShas
}

Write-Host '6/6 指向 main 分支并设置仓库信息…'
Call-GH PATCH "/repos/$($me.login)/$RepoName/git/refs/heads/main" @{ sha = $commitRes.sha; force = $true } | Out-Null
Call-GH PATCH "/repos/$($me.login)/$RepoName" @{
    description = $Description
    homepage    = ''
} | Out-Null
try {
    Call-GH PUT "/repos/$($me.login)/$RepoName/topics" @{ names = @('sfml', 'box2d', 'cpp', 'game', 'windows', 'minigame') } | Out-Null
} catch { Write-Warning 'topics 设置失败（不影响仓库）' }

Write-Host ''
Write-Host "完成：$($repo.html_url)"
