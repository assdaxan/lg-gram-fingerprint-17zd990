/* Modified 2026-12-18 for the 17ZD990 port. See NOTICE. */

#pragma once

#include <opencv2/core.hpp>
#include <vector>

struct SigfmImgInfo {
    std::vector<cv::KeyPoint> keypoints;
    cv::Mat descriptors;
};
