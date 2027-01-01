# Copyright (c) 2026 International Color Consortium.
#                 All rights reserved.
#                 https://color.org
#
# This source file is licensed under the BSD 3-Clause "New" or "Revised"
# License used by ICC software projects.

# Keep the tag with the digest so Dependabot can refresh it. The apt pins
# below, base_os_version in project.yaml, and the ClusterFuzzLite action images
# pinned in ci-clusterfuzzlite.yml must stay on the same Ubuntu 24.04 line.
FROM gcr.io/oss-fuzz-base/base-builder:ubuntu-24-04@sha256:a8afac76d8d4c0a9df880108400a35421ba02a94fe6fe8bd6a11ce17bad5600f

RUN apt-get update -qq && \
    apt-get install -y --no-install-recommends \
      libxml2-dev=2.9.14+dfsg-1.3ubuntu3.10 \
      nlohmann-json3-dev=3.11.3-1 && \
    rm -rf /var/lib/apt/lists/*

COPY . $SRC/iccDEV
WORKDIR $SRC/iccDEV
COPY .clusterfuzzlite/build.sh $SRC/build.sh
