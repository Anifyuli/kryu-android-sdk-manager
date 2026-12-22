# Copr "make_srpm" entry point (webhook builds from GitHub):
#   make -f .copr/Makefile srpm outdir=<dir>
# Tagged commits build as <version>-1; other commits get a snapshot suffix
# so every push is a newer, upgradeable RPM (written into the SRPM's spec,
# so it survives Copr's rebuild).
top     := $(abspath $(dir $(lastword $(MAKEFILE_LIST)))/..)
# Copr passes spec=<checkout dir>, so use our own name for the spec file.
specfile := $(top)/kryu-android-sdk-manager.spec
outdir  ?= $(CURDIR)
name    := kryu-android-sdk-manager

srpm:
	command -v git >/dev/null || dnf -y install git-core
	command -v rpmbuild >/dev/null || dnf -y install rpm-build
	git config --global --add safe.directory '*'
	cd $(top) && \
	ver=$$(sed -n 's/^Version:[[:space:]]*//p' $(specfile)) && \
	if git describe --exact-match --tags HEAD >/dev/null 2>&1; then snap=; \
	else snap=.$$(git log -1 --format=%cd --date=format:%Y%m%d).git$$(git rev-parse --short HEAD); fi && \
	git archive --prefix=$(name)-$$ver/ -o $(outdir)/$(name)-$$ver.tar.gz HEAD && \
	{ [ -z "$$snap" ] || echo "%global snapshot $$snap"; cat $(specfile); } > $(outdir)/$(name).spec && \
	rpmbuild -bs $(outdir)/$(name).spec --define "_sourcedir $(outdir)" --define "_srcrpmdir $(outdir)"
