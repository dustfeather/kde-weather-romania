# SPDX-FileCopyrightText: 2026 Catalin Teodorescu
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Build and check environment. The plugin needs Plasma 6.7's weather ion
# headers, which no GitHub-hosted runner image ships, so CI runs here.
# Dependabot keeps the base image digest current; the apt packages are not
# pinned and move to the newest archive version on every image build.
FROM ubuntu:27.04@sha256:b64697216c22662a1a233b17efe743e2776cc7f2f01dfa708741ecff17e263a1

ENV DEBIAN_FRONTEND=noninteractive

# Timeouts and retries: a stalled mirror otherwise hangs the job until its timeout.
RUN printf 'Acquire::http::Timeout "30";\nAcquire::Retries "3";\n' > /etc/apt/apt.conf.d/80-ci-network \
    && apt-get update \
    && apt-get install -y --no-install-recommends \
        ca-certificates curl git cmake make g++ extra-cmake-modules \
        plasma-widgets-addons-dev qt6-base-dev qt6-declarative-dev \
        libkf6kio-dev libkf6i18n-dev libkf6unitconversion-dev \
        libkf6coreaddons-dev libkf6holidays-dev \
        clang-format clang-tidy shellcheck appstream \
    && rm -rf /var/lib/apt/lists/*

# Not packaged by Ubuntu. Pinned by version and checksum; bump both together
# from https://github.com/rhysd/actionlint/releases.
ARG ACTIONLINT_VERSION=1.7.12
ARG ACTIONLINT_SHA256=8aca8db96f1b94770f1b0d72b6dddcb1ebb8123cb3712530b08cc387b349a3d8
RUN curl -fsSL --retry 3 -o /tmp/actionlint.tar.gz \
        "https://github.com/rhysd/actionlint/releases/download/v${ACTIONLINT_VERSION}/actionlint_${ACTIONLINT_VERSION}_linux_amd64.tar.gz" \
    && echo "${ACTIONLINT_SHA256}  /tmp/actionlint.tar.gz" | sha256sum -c - \
    && tar -xzf /tmp/actionlint.tar.gz -C /usr/local/bin actionlint \
    && rm /tmp/actionlint.tar.gz
