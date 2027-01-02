# PyPI 发布配置（仅仓库所有者可发布）

本仓库通过 **PyPI Trusted Publishing（GitHub OIDC）** 发布 Python 绑定包 `symcpp`
（源码位于 `bindings/python/`）。工作流为 `.github/workflows/publish-pypi.yml`。
发布链路不保存、也不读取任何 PyPI API Token。

## 权限模型

- **唯一发布人**：仓库所有者 `Cream-CN`。只有所有者能审批 GitHub Environment `pypi` 的部署，从而触发 PyPI 签发短时 OIDC 凭证。
- **拥有代码提交权限的维护者不能发布**：他们可以提交代码、创建 PR、甚至创建 `v*` 的 GitHub Release 来跑构建，但 `publish` job 会停在 `pypi` 环境的等待审批状态；他们既不在环境审批人列表里，也没有 PyPI 项目权限，因此拿不到发布凭证，也无法通过 PyPI 网页发布。
- **不使用 PyPI API Token**：仓库 Settings → Secrets 中不要配置 `PYPI_API_TOKEN` 或其他 PyPI 密码；`publish-pypi.yml` 只申请 `id-token: write`。
- **不要给维护者仓库 Admin 或 PyPI 项目 Owner/Maintainer 权限**：修改 GitHub Environment 保护规则需要仓库 Admin；修改 PyPI Trusted Publisher 需要 PyPI 项目所有者。代码提交权限（write）不应包含这两者。
- **滚动 `Build` 预发布不会触发发布**：`symcpp-build.yml` 创建的 `Build` release 是 prerelease；发布工作流只在“非 prerelease、由 `Cream-CN` 发布、tag 以 `v` 开头、且 tag 等于 `bindings/python/pyproject.toml` 中的版本（`v<version>`）”时运行。`github.actor == 'Cream-CN'` 是工作流层的额外限制，与 `pypi` 环境审批互为双保险。

## 一次性外部配置（仓库所有者完成）

以下两项位于 GitHub / PyPI 的设置中，无法只靠提交文件完成；配置一次后长期有效。

### 1. GitHub Environment `pypi`（仓库 Settings → Environments）

新建或编辑名为 `pypi` 的环境：

1. **Required reviewers**：只添加 `Cream-CN`（只勾选自己）。不要添加其他维护者或团队；建议同时开启 **Prevent self-review**（如果不需要自己代替他人审批，保持只有唯一审批人即可）。
2. **Deployment branches and tags**：选择 *Selected branches and tags*，添加 tag 规则 `v*`（或更严格的 `v[0-9]+.[0-9]+.[0-9]+`）。不要允许所有分支/标签部署。
3. **Secrets**：该环境不需要也不应配置任何 PyPI Token。

对应 `publish` job 已经声明：

```yaml
environment:
  name: pypi
  url: https://pypi.org/p/symcpp
```

### 2. PyPI Trusted Publisher（PyPI → 项目 `symcpp` → Publishing）

在 PyPI 账户中为 `symcpp` 项目添加 Trusted Publisher（项目尚未创建时使用 *Add a new pending publisher*）：

| 字段 | 值 |
|---|---|
| PyPI Project Name | `symcpp` |
| Owner | `Cream-CN` |
| Repository name | `symcpp` |
| Workflow name | `publish-pypi.yml` |
| Environment name | `pypi` |

注意：

- PyPI 的 Workflow name 只填文件名 `publish-pypi.yml`，不要带 `.github/workflows/` 前缀。
- Environment name 必须与 GitHub Environment 完全一致（`pypi`）。
- **只**配置这一个 Trusted Publisher；不要给未来维护者添加 PyPI 项目的 Owner/Maintainer/Collaborator 权限，也不要创建 API Token。
- 如果项目名 `symcpp` 已被他人占用，需要先换成可用的发行名；此时同步修改 `bindings/python/pyproject.toml` 的 `project.name`、工作流中的 `url` 以及本表的 Project Name。

## 发布流程

1. 修改 `bindings/python/pyproject.toml` 中的 `version` 并提交到 `master`/`dev`（版本必须递增，PyPI 不接受同一版本的重复上传）。
2. 在 GitHub 上以新版本创建 tag `vX.Y.Z`，并创建**非 prerelease** 的 Release（例如 `v0.1.0`）。
3. `Publish PyPI` 工作流运行：
   - `build` job：校验 tag 与 `bindings/python` 版本一致，构建 sdist + wheel，`twine check --strict` 校验，上传 `pypi-dist` artifact。
   - `publish` job：进入 `pypi` 环境并等待审批；只有 `Cream-CN` 审批后才会执行 `pypa/gh-action-pypi-publish` 获取 OIDC token 并上传 PyPI。
4. 若 tag 是 `Build` prerelease 或 tag 与版本不匹配，`build`/`publish` 均跳过。

## 验证配置（不实际发布）

合并前可用 `actionlint` 检查工作流；本地演练构建：

```bash
cd bindings/python
python3 -m pip install --upgrade build twine
python3 -m build --outdir "$PWD/dist"
python3 -m twine check --strict dist/*
```

> 注意：不要在仓库根目录执行 `python3 -m build`——根目录的 `build/` 构建目录会遮蔽 `build` 包；工作流已设置 `working-directory: bindings/python`。

## 如果以后邀请维护者

- 仅在 GitHub 给其 `Write` 权限，不给 `Admin`（Admin 才能改 Environment 保护规则）。
- 不添加到 PyPI 项目成员，不共享 PyPI 账号/2FA，不创建 API Token。
- 他们可以直接提交代码或创建 PR；发布动作必须由 `Cream-CN` 在 Release 触发后于 Actions 页面手动 Approve `pypi` 部署。
