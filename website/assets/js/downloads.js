(() => {
    "use strict";

    const r2DownloadsBaseByHost = {
        "staging.avara3d.net":
            "https://cdn.avara3d.net/staging/downloads/",
        "avara3d.net":
            "https://cdn.avara3d.net/production/downloads/"
    };

    const downloadsBase =
        r2DownloadsBaseByHost[window.location.hostname] ||
        new URL("downloads/", window.location.href).href;

    document
        .querySelectorAll("[data-download-checksum]")
        .forEach((link) => {
            const channel = link.dataset.downloadChecksum;

            link.href = new URL(
                `${channel}/SHA256SUMS`,
                downloadsBase
            ).href;
        });

    void loadDownloads();

    async function loadDownloads() {
        const stablePanel = document.querySelector('[data-download-channel="stable"]');
        const previewPanel = document.querySelector('[data-download-channel="testing"]');

        // Render Stable as soon as it loads. Keep Preview hidden until we can compare.
        const [stable, preview] = await Promise.all([
            loadDownloadChannel(stablePanel),
            loadDownloadChannel(previewPanel)
        ]);

        if (preview) {
            const stableBuild = buildNumberOf(stable);
            const previewBuild = buildNumberOf(preview);
            previewPanel.hidden = stableBuild !== null &&
                previewBuild !== null && previewBuild <= stableBuild;
        }
    }

    function buildNumberOf(manifest) {
        if (Number.isSafeInteger(manifest?.buildNumber)) {
            return manifest.buildNumber;
        }
        return Number.isSafeInteger(manifest?.pipelineIid) ? manifest.pipelineIid : null;
    }

    async function loadDownloadChannel(panel) {
        const channel = panel?.dataset.downloadChannel;
        const summary = panel?.querySelector("[data-download-summary]");

        if (!channel || !summary) {
            return null;
        }

        const manifestUrl = new URL(
            `${channel}/downloads.json`,
            downloadsBase
        );

        try {
            const options = { cache: "no-store" };
            let response = await fetch(manifestUrl, options);

            // Stable and preview downloads are published separately from the website.
            if (response.status === 404) {
                response = await fetch(new URL("manifest.json", manifestUrl), options);
            }

            if (!response.ok) {
                throw new Error(
                    `Manifest request failed with status ${response.status}`
                );
            }

            const manifest = await response.json();

            if (
                manifest.channel !== channel ||
                !manifest.packages ||
                typeof manifest.packages !== "object"
            ) {
                throw new Error("Invalid downloads manifest");
            }

            renderSummary(summary, manifest);

            panel
                .querySelectorAll("[data-download-platform]")
                .forEach((row) => {
                    const platform = row.dataset.downloadPlatform;
                    const link = row.querySelector("[data-download-link]");
                    const packageInfo = manifest.packages[platform];

                    if (!link) {
                        return;
                    }

                    if (!isValidPackage(packageInfo)) {
                        markUnavailable(link);
                        return;
                    }

                    const packageUrl = new URL(
                        packageInfo.filename,
                        manifestUrl
                    );

                    link.href = packageUrl.href;
                    link.download = packageInfo.filename;
                    link.textContent =
                        `Download · ${formatBytes(packageInfo.size)}`;
                    link.title = `SHA-256: ${packageInfo.sha256}`;
                    link.removeAttribute("aria-disabled");
                });

            // A channel without a usable download cannot supersede another one.
            return panel.querySelector("[data-download-link][href]") ? manifest : null;
        } catch (error) {
            summary.textContent = "Not yet published";

            panel
                .querySelectorAll("[data-download-link]")
                .forEach(markUnavailable);

            console.warn(
                `Could not load ${channel} downloads manifest:`,
                error
            );
            return null;
        }
    }

    function isValidPackage(packageInfo) {
        return (
            packageInfo &&
            typeof packageInfo.filename === "string" &&
            /^[A-Za-z0-9._-]+$/.test(packageInfo.filename) &&
            typeof packageInfo.sha256 === "string"
        );
    }

    function markUnavailable(link) {
        link.removeAttribute("href");
        link.removeAttribute("download");
        link.removeAttribute("title");
        link.setAttribute("aria-disabled", "true");
        link.textContent = "Not available";
    }

    function gitLabLink(label, url, title) {
        const link = document.createElement("a");
        link.href = url;
        link.textContent = label;
        link.title = title;
        link.target = "_blank";
        link.rel = "noopener noreferrer";
        return link;
    }

    function renderSummary(summary, manifest) {
        summary.replaceChildren();

        function append(item) {
            if (summary.hasChildNodes()) {
                summary.append(" · ");
            }
            summary.append(item);
        }

        if (
            typeof manifest.version === "string" &&
            /^\d+\.\d+\.\d+$/.test(manifest.version)
        ) {
            append(`v${manifest.version}`);
        }

        const buildNumber = buildNumberOf(manifest);
        if (buildNumber !== null) {
            const label = `build ${buildNumber}`;
            // The pipeline URL uses GitLab's global ID, not the project build number.
            const pipelineUrl = manifest.pipelineUrl;
            if (
                typeof pipelineUrl === "string" &&
                /^https?:\/\/gitlab\.mkd\.net\/a3d\/avara3d\/-\/pipelines\/\d+\/?$/.test(pipelineUrl)
            ) {
                append(gitLabLink(label, pipelineUrl, `View ${label} in GitLab CI/CD`));
            } else {
                append(label);
            }
        }

        const { shortCommit, commit } = manifest;
        if (typeof shortCommit === "string" && shortCommit) {
            if (typeof commit === "string" && /^[0-9a-f]{40}$/i.test(commit)) {
                const branch = manifest.branch || manifest.channel;
                append(gitLabLink(
                    shortCommit,
                    `https://gitlab.mkd.net/a3d/avara3d/-/tree/${commit}`,
                    `View ${branch} @ ${commit.slice(0, 12)} in GitLab`
                ));
            } else {
                append(shortCommit);
            }
        }

        if (!summary.hasChildNodes()) {
            summary.textContent = manifest.publicLabel || manifest.channel;
        }
    }

    function formatBytes(byteCount) {
        if (!Number.isFinite(byteCount) || byteCount < 0) {
            return "package";
        }

        if (byteCount < 1024) {
            return `${byteCount} B`;
        }

        const units = ["KB", "MB", "GB"];
        let value = byteCount / 1024;
        let unit = units[0];

        for (let index = 1;
             index < units.length && value >= 1024;
             ++index) {

            value /= 1024;
            unit = units[index];
        }

        const precision = value >= 100 ? 0 : 1;
        return `${value.toFixed(precision)} ${unit}`;
    }
})();
