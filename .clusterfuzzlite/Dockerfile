# Copyright (c) 2026 International Color Consortium.
#                 All rights reserved.
#                 https://color.org
#
# This source file is licensed under the BSD 3-Clause "New" or "Revised"
# License used by ICC software projects.

# Keep the tag with the digest so Dependabot can refresh it. base-builder:latest
# is Ubuntu 24.04; the apt pins below and the ClusterFuzzLite action images
# pinned in ci-clusterfuzzlite.yml are from the 20.04 line.
FROM gcr.io/oss-fuzz-base/base-builder:ubuntu-20-04@sha256:2de9ffe0357a6f5b533bb809e98193d148bc55e7e46c40bcbd1d44c5c07c4682

RUN apt-get update -qq && \
    apt-get install -y --no-install-recommends \
      libxml2-dev=2.9.10+dfsg-5ubuntu0.20.04.10 \
      nlohmann-json3-dev=3.7.3-1 && \
    rm -rf /var/lib/apt/lists/*

COPY . $SRC/iccDEV
WORKDIR $SRC/iccDEV
COPY .clusterfuzzlite/build.sh $SRC/build.sh
