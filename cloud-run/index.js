const SAFE_HOST_PATTERN =
    /^(?:localhost|bindicator\.local|[a-z0-9-]+\.local|(?:10|127)\.\d{1,3}\.\d{1,3}\.\d{1,3}|192\.168\.\d{1,3}\.\d{1,3}|172\.(?:1[6-9]|2\d|3[01])\.\d{1,3}\.\d{1,3})(?::\d{1,5})?$/i;

exports.alldone = async (req, res) => {
    const { code, state } = req.query;

    if (!code || !state || typeof code !== "string" || typeof state !== "string") {
        return res.status(400).send("Missing 'code' or 'state' parameter.");
    }

    try {
        const decodedState = decodeURIComponent(state);
        const stateParams = new URLSearchParams(decodedState);
        const deviceIp = stateParams.get("device_ip");
        const callbackPath = stateParams.get("callback_path");

        if (!deviceIp || !callbackPath) {
            return res
                .status(400)
                .send("Missing 'device_ip' or 'callback_path' in state.");
        }

        if (!SAFE_HOST_PATTERN.test(deviceIp)) {
            return res.status(400).send("Invalid 'device_ip' in state.");
        }

        if (callbackPath !== "/oauth_callback") {
            return res.status(400).send("Invalid 'callback_path' in state.");
        }

        const redirectUrl = `http://${deviceIp}${callbackPath}?code=${encodeURIComponent(code)}`;
        return res.redirect(302, redirectUrl);
    } catch (error) {
        console.error("Error processing request:", error);
        return res.status(500).send("Internal Server Error");
    }
};
