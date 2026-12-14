from functools import lru_cache
from pathlib import Path
import re
import subprocess
from urllib.parse import quote, unquote


@lru_cache
def revision(root):
    try:
        return subprocess.check_output(
            ['git', 'rev-parse', 'HEAD'], cwd=root, text=True, stderr=subprocess.DEVNULL
        ).strip()
    except (OSError, subprocess.CalledProcessError):
        return 'main'


def on_page_markdown(markdown, *, page, config, **kwargs):
    docs = Path(config.docs_dir).resolve()
    source = Path(page.file.abs_src_path).parent

    def repository_link(match):
        path, _, anchor = match[1].partition('#')
        target = (source / unquote(path)).resolve()
        if target.is_relative_to(docs) or not target.is_relative_to(docs.parent) or not target.exists():
            return match[0]
        kind = 'tree' if target.is_dir() else 'blob'
        name = quote(target.relative_to(docs.parent).as_posix())
        suffix = '#' + anchor if anchor else ''
        return f']({config.repo_url}/{kind}/{revision(docs.parent)}/{name}{suffix})'

    return re.sub(r'\]\((\.\./[^)]+)\)', repository_link, markdown)
