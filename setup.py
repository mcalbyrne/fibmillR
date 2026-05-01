"""
FibmillR - Atlas Image Analysis for Identifying Millable Areas in Cryo-FIB/SEM
"""

from setuptools import setup, find_packages

with open("README.md", "r", encoding="utf-8") as fh:
    long_description = fh.read()

setup(
    name="fibmillR",
    version="0.1.0",
    author="Matthew Byrne",
    description="Atlas Image Analysis for Identifying Millable Areas in Cryo-FIB/SEM",
    long_description=long_description,
    long_description_content_type="text/markdown",
    packages=find_packages(),
    python_requires=">=3.9",
    install_requires=[
        "ultralytics>=8.0.0",
        "mrcfile>=1.4.3",
        "numpy>=1.24.0",
        "pandas>=2.0.0",
        "Pillow>=9.5.0",
        "tqdm>=4.65.0",
        "opencv-python>=4.7.0",
        "shapely>=2.0.0",
    ],
    extras_require={
        "dev": [
            "pytest>=7.0.0",
            "pytest-cov>=4.0.0",
            "black>=23.0.0",
            "flake8>=6.0.0",
        ],
    },
    entry_points={
        "console_scripts": [
            "fibmillR=fibmillR.cli:main",
        ],
    },
    classifiers=[
        "Development Status :: 3 - Alpha",
        "Intended Audience :: Science/Research",
        "License :: OSI Approved :: MIT License",
        "Programming Language :: Python :: 3",
        "Programming Language :: Python :: 3.9",
        "Programming Language :: Python :: 3.10",
        "Programming Language :: Python :: 3.11",
        "Topic :: Scientific/Engineering :: Bio-Informatics",
        "Topic :: Scientific/Engineering :: Image Processing",
    ],
)
